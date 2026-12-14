#include "Scenes.h"

#include <algorithm>
#include <atomic>
#include <charconv>
#include <chrono>
#include <deque>
#include <future>
#include <string>
#include <thread>
#include <utility>

#include <cocos2d.h>
#include <ui/UIEditBox/UIEditBox.h>
#include <ui/UIScale9Sprite.h>

#include "BattleSession.h"

namespace game {
namespace {

using namespace cocos2d;
using namespace std::chrono_literals;
using Key = EventKeyboard::KeyCode;
constexpr auto kFont = "fonts/NotoSansSC-Regular.otf";
const Color3B kText(239, 242, 249);
const Color3B kFocused(124, 223, 219);

Label* Text(Node& parent, const std::string& value, float size, Vec2 position) {
    auto* label = Label::createWithTTF(value, kFont, size);
    label->setPosition(position);
    parent.addChild(label);
    return label;
}

void Background(Scene& scene, const char* title) {
    scene.setName(title);
    scene.addChild(LayerColor::create(Color4B(19, 32, 43, 255)));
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

void ShowEnd(const char* title, const char* message) {
    auto* scene = Scene::create();
    Background(*scene, title);
    Text(*scene, title, 44, {480, 383});
    Text(*scene, message, 22, {480, 302});
    Action(*Actions(*scene), "返回主菜单", {480, 213}, [](Ref*) { OpenMenu(); });
    Keyboard(*scene, [](Key key) {
        if (key == Key::KEY_ESCAPE || key == Key::KEY_G || key == Key::KEY_ENTER ||
            key == Key::KEY_F) {
            OpenMenu();
        }
    });
    Director::getInstance()->replaceScene(scene);
}

core::BattleConfig MakeBattle() {
    core::BattleConfig config;
    config.playerCount = 2;
    config.enemyCount = 1;
    config.enemyIds[0] = 0;
    for (std::uint8_t i = 0; i < config.playerCount; ++i) {
        auto& player = config.players[i];
        const auto& character = core::kCharacters[i];
        player.characterId = i;
        player.deckCount = character.starterCount;
        std::copy_n(character.starterDeck, player.deckCount, player.deck);
        for (std::uint8_t relic = 0; relic < core::kRelicCount; ++relic) {
            player.relics[player.relicCount++] = relic;
        }
    }
    return config;
}

}  // namespace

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

std::string EventText(const core::Event& event) {
    const auto amount = std::to_string(event.amount);
    switch (event.type) {
    case core::EventType::Damage:
        return "伤害 " + amount + "    破盾 " + std::to_string(event.shieldAbsorbed) +
               "    掉血 " + std::to_string(event.hpLost);
    case core::EventType::Heal: return "回复 " + amount + " 点生命";
    case core::EventType::StatusApplied: return "状态变化 " + amount;
    case core::EventType::ShieldChanged: return "护盾变化 " + amount;
    case core::EventType::ShieldCleared: return "护盾清空";
    case core::EventType::CardMoved: return event.movedToDiscard ? "弃牌" : "抽牌";
    case core::EventType::EnergyChanged: return "能量变化 " + amount;
    case core::EventType::IntentChanged: return "敌人意图已更新";
    case core::EventType::PhaseChanged: return "回合阶段推进";
    case core::EventType::ActorDowned: return "角色倒下";
    }
    return {};
}

class LanBattleScene final : public Scene {
public:
    explicit LanBattleScene(std::unique_ptr<net::BattleSession> session)
        : session_(std::move(session)) {}

    bool init() override {
        if (!Scene::init()) {
            return false;
        }
        Background(*this, "战斗");
        header_ = Text(*this, "", 29, {480, 552});
        team_ = Text(*this, "", 23, {480, 474});
        enemy_ = Text(*this, "", 23, {480, 394});
        event_ = Text(*this, "", 21, {480, 323});
        menu_ = Actions(*this);
        Keyboard(*this, [this](Key key) { HandleKey(key); });
        schedule([this](float dt) { Tick(dt); }, 0.05f, "battle");
        Render();
        return true;
    }

private:
    void Consume(net::BattleTick tick) {
        if (tick.error != net::LanError::None) {
            closing_ = true;
            Director::getInstance()->replaceScene(CreateMainMenu(LanErrorText(tick.error)));
            return;
        }
        if (tick.appliedEvents) {
            events_.insert(events_.end(), tick.appliedEvents->begin(), tick.appliedEvents->end());
            activeCard_.reset();
            refresh_ = true;
        } else if (tick.code) {
            event_->setString(*tick.code == core::StepCode::StaleRequest
                ? "回合已更新，请重新选择" : "该操作未能执行");
            refresh_ = true;
        }
    }

    void Tick(float dt) {
        if (closing_) {
            return;
        }
        const auto now = net::LanClock::now();
        if (session_->World().State().outcome == core::Outcome::Ongoing) {
            Consume(session_->Poll(now + 1ms));
            if (closing_) {
                return;
            }
        }
        eventTime_ -= dt;
        if (eventTime_ <= 0 && !events_.empty()) {
            event_->setString(EventText(events_.front()));
            event_->stopAllActions();
            event_->setOpacity(150);
            event_->runAction(FadeTo::create(0.1f, 255));
            events_.pop_front();
            eventTime_ = 0.12f;
            refresh_ = true;
        }
        if (eventTime_ <= 0 && events_.empty()) {
            const auto outcome = session_->World().State().outcome;
            if (outcome != core::Outcome::Ongoing) {
                closing_ = true;
                ShowEnd("联机结算", outcome == core::Outcome::Victory ? "胜利" : "失败");
                return;
            }
            if (playingEvents_) {
                refresh_ = true;
            }
        }
        if (refresh_) {
            Render();
        }
    }

    void Render() {
        refresh_ = false;
        const auto& state = session_->World().State();
        const auto actor = session_->LocalActor();
        const auto& player = state.actors[actor];
        playingEvents_ = eventTime_ > 0 || !events_.empty();
        header_->setString("第 " + std::to_string(state.round) + " 回合    你是" +
                           core::kCharacters[player.characterId].name);
        std::string team;
        for (core::ActorId i = 0; i < state.playerCount; ++i) {
            const auto& ally = state.actors[i];
            team += std::string(i == actor ? "你  " : "队友  ") +
                core::kCharacters[ally.characterId].name + "  " + std::to_string(ally.hp) +
                "/" + std::to_string(ally.maxHp) + "  盾 " + std::to_string(ally.shield) +
                "  能量 " + std::to_string(ally.energy) + "     ";
        }
        team_->setString(team);
        const auto& enemy = state.actors[core::kEnemyActorBase];
        enemy_->setString(std::string(core::kEnemies[enemy.enemyId].name) + "  " +
            std::to_string(enemy.hp) + "/" + std::to_string(enemy.maxHp) +
            "  盾 " + std::to_string(enemy.shield) + "  意图 " + core::kIntents[enemy.intent].name);

        menu_->removeAllChildren();
        buttons_.clear();
        if (!playingEvents_ && !session_->Pending() && !player.hasEndedTurn && player.hp > 0) {
            if (activeCard_) {
                DrawTargets(state);
            } else {
                DrawHand(player);
            }
        } else if (!playingEvents_ && (player.hasEndedTurn || session_->Pending())) {
            event_->setString(session_->Pending() ? "等待主机确认" : "等待队友行动");
        }
        Add("退出联机", {815, 65}, [this](Ref*) { Leave(); });
        index_ = std::min(index_, buttons_.size() - 1);
        buttons_[index_]->setColor(kFocused);
    }

    void DrawHand(const core::ActorState& player) {
        for (std::uint8_t i = 0; i < player.handCount; ++i) {
            const auto& card = core::kCards[player.hand[i]];
            auto label = std::string(card.name) + " · " + std::to_string(card.cost);
            Vec2 position(125.0f + 177.0f * (i % 5), 242.0f - 62.0f * (i / 5));
            Add(label, position, [this, i](Ref*) { ChooseCard(i); });
        }
        Add("结束回合", {480, 65}, [this](Ref*) { Submit({core::Verb::EndTurn}); });
    }

    void ChooseCard(std::uint8_t index) {
        if (refresh_ || closing_) {
            return;
        }
        const auto& player = session_->World().State().actors[session_->LocalActor()];
        const auto& card = core::kCards[player.hand[index]];
        targetKind_ = core::TargetKind::Self;
        for (std::uint8_t i = 0; i < card.effectCount; ++i) {
            const auto target = card.effects[i].target;
            if (target == core::TargetKind::SingleAlly || target == core::TargetKind::SingleEnemy) {
                targetKind_ = target;
                activeCard_ = index;
                index_ = 0;
                refresh_ = true;
                return;
            }
        }
        Submit({core::Verb::PlayCard, core::kNoActor, index, core::kNoActor});
    }

    void DrawTargets(const core::BattleState& state) {
        const bool allies = targetKind_ == core::TargetKind::SingleAlly;
        const auto count = allies ? state.playerCount : state.enemyCount;
        const auto base = allies ? core::kPlayerActorBase : core::kEnemyActorBase;
        for (core::ActorId i = 0; i < count; ++i) {
            const auto target = static_cast<core::ActorId>(base + i);
            const auto& to = state.actors[target];
            if (to.hp > 0) {
                const char* name = allies ? core::kCharacters[to.characterId].name
                                          : core::kEnemies[to.enemyId].name;
                Add(name, {410.0f + 155.0f * i, 226}, [this, target](Ref*) {
                    if (activeCard_) {
                        Submit({core::Verb::PlayCard, core::kNoActor, *activeCard_, target});
                    }
                });
            }
        }
        Add("取消选牌", {480, 129}, [this](Ref*) { ClearCard(); });
    }

    void Add(const std::string& label, Vec2 position, const ccMenuCallback& callback) {
        auto* action = Action(*menu_, label, position, callback);
        action->setColor(kText);
        buttons_.push_back(action);
    }

    void Submit(core::Command command) {
        if (refresh_ || closing_) {
            return;
        }
        activeCard_.reset();
        index_ = 0;
        Consume(session_->Submit(command));
        refresh_ = true;
    }

    void ClearCard() {
        activeCard_.reset();
        index_ = 0;
        refresh_ = true;
    }

    void Leave() {
        closing_ = true;
        OpenMenu();
    }

    void HandleKey(Key key) {
        if (refresh_ || closing_) {
            return;
        }
        if (key == Key::KEY_G || key == Key::KEY_ESCAPE) {
            activeCard_ ? ClearCard() : Leave();
        } else if (key == Key::KEY_ENTER || key == Key::KEY_F) {
            buttons_[index_]->activate();
        } else if (key == Key::KEY_W || key == Key::KEY_A || key == Key::KEY_S || key == Key::KEY_D) {
            const bool previous = key == Key::KEY_W || key == Key::KEY_A;
            buttons_[index_]->setColor(kText);
            index_ = (index_ + (previous ? buttons_.size() - 1 : 1)) % buttons_.size();
            buttons_[index_]->setColor(kFocused);
        }
    }

    std::unique_ptr<net::BattleSession> session_;
    Label* header_ = nullptr;
    Label* team_ = nullptr;
    Label* enemy_ = nullptr;
    Label* event_ = nullptr;
    Menu* menu_ = nullptr;
    std::vector<MenuItemLabel*> buttons_;
    std::optional<std::uint8_t> activeCard_;
    core::TargetKind targetKind_ = core::TargetKind::Self;
    std::deque<core::Event> events_;
    std::size_t index_ = 0;
    float eventTime_ = 0;
    bool playingEvents_ = false;
    bool refresh_ = false;
    bool closing_ = false;
};

struct LobbyResult {
    std::unique_ptr<net::BattleSession> session;
    net::LanError error;
};

LobbyResult Connect(bool host, const std::string& address, std::uint16_t port,
                    const std::atomic<bool>& cancelled) {
    auto session = std::make_unique<net::BattleSession>();
    auto error = host ? session->Listen(port, MakeBattle(), 20261213u)
                      : session->Join(address.c_str(), port);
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

ui::EditBox* Field(Node& parent, const char* initial, Vec2 position, const Size& size) {
    auto* background = LayerColor::create(Color4B(36, 59, 70, 255), size.width, size.height);
    background->setPosition(position - Vec2(size.width / 2, size.height / 2));
    parent.addChild(background);
    auto* field = ui::EditBox::create(size, ui::Scale9Sprite::create());
    field->setPosition(position);
    field->setFontSize(21);
    field->setInputMode(ui::EditBox::InputMode::SINGLE_LINE);
    field->setText(initial);
    parent.addChild(field);
    return field;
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
        Text(*this, "主机 · 战士    客机 · 法师", 21, {480, 429});
        Text(*this, "主机 IPv4", 19, {360, 362});
        Text(*this, "端口", 19, {635, 362});
        ip_ = Field(*this, "127.0.0.1", {360, 313}, {240, 43});
        port_ = Field(*this, "37777", {635, 313}, {116, 43});
        status_ = Text(*this, "", 19, {480, 167});
        auto* menu = Actions(*this);
        Action(*menu, "建房并准备", {330, 236}, [this](Ref*) { Begin(true); });
        Action(*menu, "加入并准备", {630, 236}, [this](Ref*) { Begin(false); });
        Action(*menu, "返回主菜单", {480, 82}, [this](Ref*) { Leave(); });
        Keyboard(*this, [this](Key key) {
            if (key == Key::KEY_ESCAPE || key == Key::KEY_G) {
                Leave();
            }
        });
        schedule([this](float) { UpdateLobby(); }, 0.05f, "lobby");
        return true;
    }

private:
    void Begin(bool host) {
        if (work_.valid() || *cancelled_) {
            return;
        }
        const std::string portText(port_->getText());
        std::uint16_t port = 0;
        const auto end = portText.data() + portText.size();
        const auto parsed = std::from_chars(portText.data(), end, port);
        if (parsed.ec != std::errc{} || parsed.ptr != end || port == 0) {
            status_->setString("端口应为 1–65535");
            return;
        }
        status_->setString(host ? "已准备，等待客机加入" : "正在连接主机");
        std::promise<LobbyResult> result;
        work_ = result.get_future();
        try {
            std::thread([host, port, address = std::string(ip_->getText()), stopped = cancelled_,
                         result = std::move(result)]() mutable {
                try {
                    result.set_value(Connect(host, address, port, *stopped));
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
        auto* battle = new LanBattleScene(std::move(result.session));
        if (!battle->init()) {
            delete battle;
            status_->setString("无法打开战斗场景");
            return;
        }
        battle->autorelease();
        Director::getInstance()->replaceScene(battle);
    }

    void Leave() {
        *cancelled_ = true;
        OpenMenu();
    }

    ui::EditBox* ip_ = nullptr;
    ui::EditBox* port_ = nullptr;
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
