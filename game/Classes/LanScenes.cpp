#include "Scenes.h"

#include <atomic>
#include <charconv>
#include <chrono>
#include <future>
#include <string>
#include <thread>
#include <utility>

#include <cocos2d.h>

#include "BattleView.h"
#include "DemoArt.h"

namespace game {
namespace {

using namespace cocos2d;
using namespace std::chrono_literals;
using Key = EventKeyboard::KeyCode;
constexpr auto kFont = "fonts/zw-ZCOOLXiaoWei-Regular.ttf";
Label* Text(Node& parent, const std::string& value, float size, Vec2 position) {
    auto* label = Label::createWithTTF(value, kFont, size);
    label->setPosition(position);
    label->setTextColor({253,221,164,255});
    parent.addChild(label);
    return label;
}

void Background(Scene& scene, const char* title) {
    scene.setName(title);
    art::Backdrop(scene, art::kMenu);
    art::Panel(scene, {480,300}, {960,600}, {22,11,18,100});
    art::Panel(scene, {480,297}, {596,504}, {183,133,65,245});
    art::Panel(scene, {480,297}, {592,500}, {30,18,21,246});
    art::Panel(scene, {480,397}, {464,1}, {187,136,70,220});
    art::Panel(scene, {480,126}, {290,46}, {219,170,88,255});
    art::Panel(scene, {480,126}, {286,42}, {126,54,33,255});
    art::Panel(scene, {480,78}, {174,33}, {64,39,32,255});
    for (float x : {330.f,630.f}) {
        art::Panel(scene, {x,236}, {212,50}, {188,131,65,245});
        art::Panel(scene, {x,236}, {209,47}, {92,38,32,255});
    }
}

Menu* Actions(Node& parent) {
    auto* menu = Menu::create();
    menu->setPosition(Vec2::ZERO);
    parent.addChild(menu);
    return menu;
}

MenuItemLabel* Action(Menu& menu, const std::string& value, Vec2 position,
                      const ccMenuCallback& callback) {
    auto* label = Label::createWithTTF(value, kFont, 21);
    auto* item = MenuItemLabel::create(label, callback);
    item->setPosition(position);
    menu.addChild(item);
    return item;
}

void Keyboard(Scene& scene, std::function<void(Key)> callback) {
    auto* listener = EventListenerKeyboard::create();
    listener->onKeyPressed = [callback = std::move(callback)](Key key, Event*) { callback(key); };
    scene.getEventDispatcher()->addEventListenerWithSceneGraphPriority(listener, &scene);
}

void OpenMenu() {
    Director::getInstance()->replaceScene(CreateMainMenu());
}

}  // namespace

bool VerifyLanLoadout() {
    const auto config = net::MakeLanBattle();
    for (int i = 0; i < config.playerCount; ++i) {
        const auto& player = config.players[i];
        int expected = 0;
        for (core::RelicId id = 0; id < core::kRelicCount; ++id) {
            if (core::kRelics[id].obtain != core::RelicObtain::Initial) continue;
            if (expected >= player.relicCount || player.relics[expected++] != id) return false;
        }
        if (expected != player.relicCount) return false;
    }
    return config.playerCount == 2;
}

// 外部链接：BattleView.h 已声明，BattleView.cpp 也调它（联机错误提示的同一份文案）。
const char* LanErrorText(net::LanError error) {
    switch (error) {
    case net::LanError::VersionMismatch: return "协议版本不同，请使用同一个包";
    case net::LanError::Timeout: return "连接超时";
    case net::LanError::SocketError: return "请检查房间地址、端口和网络连接";
    case net::LanError::BadSnapshot: return "战斗快照校验失败";
    case net::LanError::Disconnected: return "对方已断开连接";
    default: return "联机消息处理失败";
    }
}

namespace {

struct LobbyResult {
    std::unique_ptr<net::BattleSession> session;
    net::LanError error;
};

LobbyResult Connect(bool host, const std::string& address, std::uint16_t port,
                    const std::atomic<bool>& cancelled, bool chapter) {
    auto session = std::make_unique<net::BattleSession>();
    net::LanError error;
    if (!host) error = session->Join(address.c_str(), port);
    else if (chapter) error = session->ListenChapter(port,net::MakeLanBattle(),net::kLanChapterSeed,net::DealChapterRewards);
    else error = session->Listen(port, net::MakeLanBattle(), 20261213u);
    if (host && error == net::LanError::None) {
        do {
            if (cancelled) {
                return {nullptr, net::LanError::Disconnected};
            }
            error = session->AcceptGuest(net::LanClock::now() + 120ms);
        } while (error == net::LanError::Timeout);
    }
    if (error != net::LanError::None) {
        session.reset();
    }
    return {std::move(session), error};
}

struct LobbyField {
    Rect bounds;
    std::string value;
    Label* label = nullptr;
    LayerColor* underline = nullptr;

    void Create(Node& scene, const char* name) {
        const Vec2 center(bounds.getMidX(),bounds.getMidY());
        art::Panel(scene,center,bounds.size,{64,42,38,255});
        underline = LayerColor::create({235,184,94,255},bounds.size.width,2);
        underline->setPosition(bounds.origin);
        scene.addChild(underline);
        label = Text(scene,value,21,center);
        label->setName(name);
        Show(false);
    }

    void Show(bool active) const {
        label->setString(active ? value+"|" : value);
        label->setTextColor(Color4B(active ? art::kFocus : art::kText));
        underline->setVisible(active);
    }
};

bool ValidAddress(const std::string& value) {
    const char* p = value.data();
    const char* end = p + value.size();
    for (int i=0; i<4; ++i) {
        unsigned part = 0;
        const auto result = std::from_chars(p,end,part);
        if (result.ec != std::errc{} || part > 255 ||
            (result.ptr-p > 1 && *p == '0')) return false;
        p = result.ptr;
        if (i == 3) return p == end;
        if (p == end || *p++ != '.') return false;
    }
    return false;
}

bool ParsePort(const std::string& text, std::uint16_t& port) {
    const auto end = text.data()+text.size();
    const auto parsed = std::from_chars(text.data(),end,port);
    return parsed.ec == std::errc{} && parsed.ptr == end && port != 0;
}

class LobbyScene final : public Scene {
public:
    ~LobbyScene() override { *cancelled_ = true; }

    bool init() override {
        if (!Scene::init()) {
            return false;
        }
        Background(*this, "联机大厅");
        Text(*this, "联机大厅", 44, {480, 497});
        Text(*this, "主机 / 战士    客机 / 法师", 21, {480, 429});
        Text(*this, "主机 IPv4", 19, {360, 362});
        Text(*this, "端口", 19, {635, 362});
        ip_.Create(*this,"host-ip");
        port_.Create(*this,"host-port");
        status_ = Text(*this, "点击地址或端口即可编辑", 16, {480, 179});
        auto* menu = Actions(*this);
        Action(*menu, "创建单场房间", {330, 236}, [this](Ref*) { Begin(true); });
        Action(*menu, "加入房间并准备", {630, 236}, [this](Ref*) { Begin(false); });
        Action(*menu, "创建七站冒险房间", {480, 126}, [this](Ref*) { Begin(true,true); });
        Text(*this, "七站冒险 = 7 个节点：5 场战斗 + 宝箱 + 营火", 15, {480, 277});
        Action(*menu, "返回主菜单", {480, 78}, [this](Ref*) { Leave(); });
        Keyboard(*this, [this](Key key) { Press(key); });
        auto* mouse = EventListenerMouse::create();
        mouse->onMouseDown = [this](EventMouse* e) {
            if (e->getMouseButton() != EventMouse::MouseButton::BUTTON_LEFT) return;
            const Vec2 p(e->getCursorX(),e->getCursorY());
            Focus(ip_.bounds.containsPoint(p) ? &ip_ : port_.bounds.containsPoint(p) ? &port_ : nullptr);
        };
        getEventDispatcher()->addEventListenerWithSceneGraphPriority(mouse,this);
        schedule([this](float) { UpdateLobby(); }, 0.05f, "lobby");
        return true;
    }

private:
    void Focus(LobbyField* next) {
        if (work_.valid() || *cancelled_ || editing_ == next) return;
        if (editing_) editing_->Show(false);
        editing_ = next;
        if (editing_) {
            original_ = editing_->value;
            replace_ = true;
            editing_->Show(true);
        }
        status_->setString(editing_ ? "直接输入替换    Tab 切换    Enter 保存    Esc 取消" : "");
    }

    void Press(Key key) {
        if (!editing_) {
            if (key == Key::KEY_TAB) Focus(&ip_);
            else if (key == Key::KEY_ESCAPE || key == Key::KEY_G) Leave();
            return;
        }
        auto& value = editing_->value;
        if (key == Key::KEY_ESCAPE) {
            value = original_;
            return Focus(nullptr);
        }
        if (key == Key::KEY_ENTER || key == Key::KEY_KP_ENTER || key == Key::KEY_TAB) {
            std::uint16_t port{};
            if (editing_ == &port_ && !ParsePort(value,port)) {
                status_->setString("端口范围为 1 到 65535");
                return;
            }
            if (editing_ == &ip_ && !ValidAddress(value)) {
                status_->setString("请输入有效的 IPv4 地址");
                return;
            }
            return Focus(key == Key::KEY_TAB ? (editing_ == &ip_ ? &port_ : &ip_) : nullptr);
        }
        if (key == Key::KEY_BACKSPACE) {
            if (!value.empty()) value.pop_back();
        } else if (key == Key::KEY_DELETE) {
            value.clear();
        } else {
            const bool dot = key == Key::KEY_PERIOD && editing_ == &ip_;
            if (!dot && (key < Key::KEY_0 || key > Key::KEY_9)) return;
            if (replace_) value.clear();
            // Keep one excess digit visible so an invalid port cannot silently become valid.
            if (value.size() < (editing_ == &ip_ ? 16u : 6u))
                value += dot ? '.' : static_cast<char>('0'+static_cast<int>(key)-static_cast<int>(Key::KEY_0));
        }
        replace_ = false;
        editing_->Show(true);
        status_->setString("Backspace 删除    Tab 切换    Enter 保存    Esc 取消");
    }

    void Begin(bool host, bool chapter = false) {
        if (work_.valid() || *cancelled_) {
            return;
        }
        Focus(nullptr);
        std::uint16_t port = 0;
        if (!ParsePort(port_.value,port)) {
            Focus(&port_);
            status_->setString("端口范围为 1 到 65535");
            return;
        }
        if (!host && !ValidAddress(ip_.value)) {
            Focus(&ip_);
            status_->setString("请输入有效的 IPv4 地址");
            return;
        }
        status_->setString(host ? "已准备，等待客机加入" : "正在连接主机");
        std::promise<LobbyResult> result;
        work_ = result.get_future();
        try {
            std::thread([host, chapter, port, address = ip_.value, stopped = cancelled_,
                         result = std::move(result)]() mutable {
                try {
                    result.set_value(Connect(host, address, port, *stopped, chapter));
                } catch (...) {
                    result.set_value({nullptr, net::LanError::SocketError});
                }
            }).detach();
        } catch (const std::system_error&) {
            work_ = {};
            status_->setString("无法启动联机会话");
        }
    }

    void UpdateLobby() {
        if (*cancelled_ || !work_.valid() || work_.wait_for(0ms) != std::future_status::ready) {
            return;
        }
        auto result = work_.get();
        if (result.error != net::LanError::None) {
            status_->setString(LanErrorText(result.error));
            return;
        }
        auto* battle = CreateBattleView(std::move(result.session));
        if (!battle) {
            status_->setString("无法打开战斗场景");
            return;
        }
        Director::getInstance()->replaceScene(battle);
    }

    void Leave() {
        *cancelled_ = true;
        OpenMenu();
    }

    LobbyField ip_{{240,291.5f,240,43},"127.0.0.1"};
    LobbyField port_{{577,291.5f,116,43},"37777"};
    LobbyField* editing_ = nullptr;
    std::string original_;
    bool replace_ = false;
    Label* status_ = nullptr;
    std::shared_ptr<std::atomic<bool>> cancelled_ = std::make_shared<std::atomic<bool>>(false);
    std::future<LobbyResult> work_;
};

}  // namespace

cocos2d::Scene* CreateLanLobby() {
    auto* scene = new LobbyScene;
    if (!scene->init()) {
        delete scene;
        return nullptr;
    }
    scene->autorelease();
    return scene;
}

}  // namespace game
