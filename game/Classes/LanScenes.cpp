#include "Scenes.h"

#include <algorithm>
#include <array>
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
#include "DemoArt.h"

namespace game {
namespace {

using namespace cocos2d;
using namespace std::chrono_literals;
using Key = EventKeyboard::KeyCode;
constexpr auto kFont = "fonts/NotoSansSC-Regular.otf";
using art::kText;
using art::kFocus;

Label* Text(Node& parent, const std::string& value, float size, Vec2 position) {
    auto* label = Label::createWithTTF(value, kFont, size);
    label->setTextColor(Color4B(kText));
    label->setPosition(position);
    parent.addChild(label);
    return label;
}

void Background(Scene& scene, const char* title, const char* artwork) {
    scene.setName(title);
    art::Backdrop(scene, artwork);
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
    Background(*scene, title, art::kResult);
    art::Panel(*scene, {480, 302}, {360, 250});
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

const char* CardIllustration(core::CardId id) {
    switch (id) {
    case 0:
    case 26: return "art/CA-01.png";
    case 1: return "art/CA-02.png";
    case 8: return "art/CA-09.png";
    default: return nullptr;
    }
}

MenuItemSprite* CardAction(Menu& menu, const core::CardDef& card, float width, Vec2 position,
                           const ccMenuCallback& callback) {
    const float height = width * 1.4f;
    auto* artboard = Node::create();
    artboard->setContentSize({width, height});
    artboard->setCascadeColorEnabled(true);
    const auto* frame = art::Place(*artboard, art::kCardFrame, {width / 2, height / 2}, {width, height});
    if (!frame) {
        art::Panel(*artboard, {width / 2, height / 2}, {width, height});
    }

    const Vec2 illustrationCenter(width * 0.5f, height * 0.585f);
    const Size illustrationSize(width * 0.82f, height * 0.43f);
    art::Panel(*artboard, illustrationCenter, illustrationSize, Color4B(52, 36, 27, 255));
    if (const auto* illustration = CardIllustration(card.id)) {
        art::Place(*artboard, illustration, illustrationCenter, illustrationSize);
    }
    const auto ink = frame ? Color4B(31, 22, 17, 255) : Color4B(kText);
    Text(*artboard, std::to_string(card.cost), width * 0.114f, {width * 0.101f, height * 0.917f})
        ->setTextColor(ink);
    Text(*artboard, card.name, width * 0.145f, {width * 0.563f, height * 0.917f})
        ->setTextColor(ink);
    Text(*artboard, core::IsAttackCard(card) ? "攻击" : "技能",
         width * 0.13f, {width * 0.5f, height * 0.17f});
    auto* item = MenuItemSprite::create(artboard, nullptr, callback);
    item->setCascadeColorEnabled(true);
    item->setPosition(position);
    menu.addChild(item);
    return item;
}

std::string Vitals(const core::ActorState& actor) {
    return std::to_string(actor.hp) + "/" + std::to_string(actor.maxHp) +
           "  盾 " + std::to_string(actor.shield);
}

class LanBattleScene final : public Scene {
public:
    explicit LanBattleScene(std::unique_ptr<net::BattleSession> session)
        : session_(std::move(session)) {}

    bool init() override {
        if (!Scene::init()) {
            return false;
        }
        Background(*this, "战斗", art::kArena);
        const auto& state = session_->World().State();
        for (std::size_t i = 0; i < allies_.size(); ++i) {
            const auto& ally = state.actors[i];
            const float x = 211.0f + 252.0f * static_cast<float>(i);
            if (ally.characterId < 2) {
                portraits_[i] = art::Place(*this, ally.characterId == 0 ? art::kWarrior : art::kMage,
                                           {x, 417}, {150, 193});
            }
            art::Panel(*this, {x, 307}, {196, 59});
            allies_[i] = Text(*this, "", 18, {x, 321});
            allyStats_[i] = Text(*this, "", 16, {x, 294});
        }
        if (state.actors[core::kEnemyActorBase].enemyId == 0) {
            portraits_[2] = art::Place(*this, art::kEnemy, {739, 422}, {160, 186});
        }
        art::Panel(*this, {739, 307}, {228, 59});
        enemy_ = Text(*this, "", 18, {739, 321});
        intent_ = Text(*this, "", 16, {739, 294});
        art::Panel(*this, {480, 560}, {334, 43});
        header_ = Text(*this, "", 24, {480, 560});
        art::Panel(*this, {480, 244}, {520, 32});
        event_ = Text(*this, "", 17, {480, 245});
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
        for (core::ActorId i = 0; i < state.playerCount; ++i) {
            const auto& ally = state.actors[i];
            allies_[i]->setString(std::string(i == actor ? "你 · " : "队友 · ") +
                                 core::kCharacters[ally.characterId].name);
            allyStats_[i]->setString(Vitals(ally) + "  能量 " + std::to_string(ally.energy));
            if (portraits_[i]) {
                portraits_[i]->setOpacity(ally.hp > 0 ? 255 : 88);
            }
        }
        const auto& enemy = state.actors[core::kEnemyActorBase];
        enemy_->setString(std::string(core::kEnemies[enemy.enemyId].name) + " · " + Vitals(enemy));
        intent_->setString(std::string("意图 · ") + core::kIntents[enemy.intent].name);
        if (portraits_[2]) {
            portraits_[2]->setOpacity(enemy.hp > 0 ? 255 : 88);
        }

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
        Add("退出联机", {825, 33}, [this](Ref*) { Leave(); });
        index_ = std::min(index_, buttons_.size() - 1);
        buttons_[index_]->setColor(kFocus);
    }

    void DrawHand(const core::ActorState& player) {
        const float width = player.handCount > 8 ? 82.0f : 104.0f;
        const float stride = width + 10.0f;
        const float left = 480.0f - 0.5f * stride * (static_cast<float>(player.handCount) - 1.0f);
        for (std::uint8_t i = 0; i < player.handCount; ++i) {
            const auto& card = core::kCards[player.hand[i]];
            const Vec2 position(left + stride * i, 137);
            buttons_.push_back(CardAction(*menu_, card, width, position,
                                          [this, i](Ref*) { ChooseCard(i); }));
        }
        Add("结束回合", {480, 33}, [this](Ref*) { Submit({core::Verb::EndTurn}); });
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
        event_->setString("选择目标");
        const bool allies = targetKind_ == core::TargetKind::SingleAlly;
        const auto count = allies ? state.playerCount : state.enemyCount;
        const auto base = allies ? core::kPlayerActorBase : core::kEnemyActorBase;
        for (core::ActorId i = 0; i < count; ++i) {
            const auto target = static_cast<core::ActorId>(base + i);
            const auto& to = state.actors[target];
            if (to.hp > 0) {
                const char* name = allies ? core::kCharacters[to.characterId].name
                                          : core::kEnemies[to.enemyId].name;
                Add(name, {410.0f + 155.0f * i, 151}, [this, target](Ref*) {
                    if (activeCard_) {
                        Submit({core::Verb::PlayCard, core::kNoActor, *activeCard_, target});
                    }
                });
            }
        }
        Add("取消选牌", {480, 81}, [this](Ref*) { ClearCard(); });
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
        event_->setString("");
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
            buttons_[index_]->setColor(kFocus);
        }
    }

    std::unique_ptr<net::BattleSession> session_;
    Label* header_ = nullptr;
    std::array<Label*, 2> allies_{};
    std::array<Label*, 2> allyStats_{};
    std::array<Sprite*, 3> portraits_{};
    Label* enemy_ = nullptr;
    Label* intent_ = nullptr;
    Label* event_ = nullptr;
    Menu* menu_ = nullptr;
    std::vector<MenuItem*> buttons_;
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
    art::Panel(parent, position, size, Color4B(51, 34, 27, 255));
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
        Background(*this, "联机大厅", art::kMenu);
        art::Panel(*this, {480, 300}, {637, 478});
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
