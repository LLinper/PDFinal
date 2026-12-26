#include "LanStageHud.h"
#include "DemoArt.h"
#include "BattleView.h"
#include "Scenes.h"
#include "RewardPopup.h"
#include <utility>

#include <string>

namespace game {
namespace {

using namespace cocos2d;
using namespace net;
using std::to_string;
constexpr auto font = art::kDisplayFont;

void Caption(Node& layer, const std::string& text, Vec2 point, int size) {
    auto* label = Label::createWithTTF(text,font,static_cast<float>(size));
    label->setTextColor(Color4B(art::kText));
    label->setPosition(point);
    layer.addChild(label);
}

std::string NextStop(std::uint8_t next) {
    if (next == 2) return "宝箱";
    if (next == 5) return "营火";
    const auto group = ChapterEncounter(next);
    if (!group) return "未知遭遇";
    std::string text;
    for (int i=0; i<group->enemyCount; ++i) {
        if (i) text += " + ";
        text += core::kEnemies[group->enemyIds[i]].name;
    }
    return text;
}

}  // namespace

Layer* CreateLanStageHud(const ChapterState& state, core::ActorId me,
                         std::function<void(ChapterInput)> submit, std::function<void()> requestExit) {
    if (me >= 2 || state.node > 6 || !submit || !requestExit || state.stage == Stage::Battle)
        return nullptr;
    const auto& self = state.members[me];
    auto* layer = LayerColor::create({17,12,18,238},960,600);
    if (state.stage == Stage::Final) {
        art::Hall(*layer,state.outcome == core::Outcome::Victory);
        art::Title(*layer,state.outcome == core::Outcome::Victory ? "团队胜利" : "团队战败",
                   state.outcome == core::Outcome::Victory);
        art::Hero(*layer,state.members[0].setup.characterId,{151,226},{220,310});
        if (auto* guest = art::Hero(*layer,state.members[1].setup.characterId,{809,226},{220,310}))
            guest->setFlippedX(true);
    } else {
        art::Backdrop(*layer,art::kMap);
        art::Panel(*layer,{480,300},{960,600},{19,10,13,145});
    }
    if (state.node == 5 || state.node == 2) {
        const char* icon = state.node == 5 ? "art/ICON-fire.png" :
                           state.stage == Stage::Ready ? "art/ICON-open.png" : "art/ICON-chest.png";
        art::Place(*layer,icon,{311,544},{58,58});
    }
    auto* menu = Menu::create();
    menu->setPosition(Vec2::ZERO);
    layer->addChild(menu,1);
    auto button = [&](const std::string& id, const std::string& text, Vec2 at, float width,
                      const ccMenuCallback& callback) {
        art::Panel(*layer, at, {width+3,53}, {191,144,73,255});
        art::Panel(*layer, at, {width,50}, {108,57,33,255});
        auto* label = Label::createWithTTF(text,font,20);
        label->setTextColor(Color4B(art::kFocus));
        auto* item = MenuItemLabel::create(label,callback);
        item->setContentSize({width,50});
        label->setPosition(width/2,25);
        label->setAnchorPoint({0.5f,0.5f});
        item->setName(id);
        item->setPosition(at);
        menu->addChild(item);
    };
    Caption(*layer,"双人冒险   /   第 " + to_string(state.node+1) + " / 7 站",{480,546},23);
    button("exit",state.stage == Stage::Final ? "返回菜单" : "退出房间",{875,555},134,
           [requestExit](Ref*) { requestExit(); });
    const auto node = state.node;
    if (state.stage == Stage::Final) {

        Caption(*layer,"累计回合  " + to_string(state.rounds),{480,331},23);
        Caption(*layer,"我的生命  " + to_string(self.setup.hp) + "       队友生命  " +
                to_string(state.members[1-me].setup.hp),{480,265},21);
    } else if (state.stage == Stage::Ready) {
        Caption(*layer,node == 5 ? "营火休整完成" : "本节点完成",{480,421},32);
        Caption(*layer,"我的生命  " + to_string(self.setup.hp) + "       队友生命  " +
                to_string(state.members[1-me].setup.hp),{480,358},21);
        Caption(*layer,"下一站   " + NextStop(static_cast<std::uint8_t>(node+1)),{480,310},20);
        if (!self.ready) {
            button("ready","进入下一关  Enter",{480,243},236,[submit,node](Ref*) { submit({node,ChapterAction::Ready}); });
            if (state.members[1-me].ready) Caption(*layer,"队友已准备",{480,175},18);
        } else Caption(*layer,"等待队友准备",{480,243},23);
    } else if (state.stage == Stage::Deal) {
        Caption(*layer,"等待主机发放奖励",{480,300},24);
    } else if (!self.offer.pending) {
        Caption(*layer,self.pick == Pick::Skipped ? "已跳过" : "已领取",{480,370},27);
        Caption(*layer,"等待队友选择",{480,275},22);
    } else {
        const auto& offer = self.offer;
        const bool chest = node == 2;
        if (offer.count != core::kMaxRewardChoices ||
            offer.kind != (chest ? core::RewardKind::Relic : core::RewardKind::Card)) return nullptr;
        Caption(*layer,"1 / 2 / 3 选择     S 跳过     双方独立选择",{480,51},17);
        Caption(*layer,chest ? "选择一件遗物" : "选择一张卡牌",{480,464},32);
        for (std::uint8_t i=0; i<offer.count; ++i) {
            if (chest ? offer.relics[i] >= core::kRelicCount : offer.cards[i] >= core::kCardCount)
                return nullptr;
            const float x = 230.f+250*i;
            if (!chest) {
                auto* item = MenuItem::create([submit,node,i](Ref*) { submit({node,ChapterAction::Choose,i}); });
                item->setContentSize({204,286});
                item->setPosition(x,291);
                item->setName("pick"+to_string(i));
                DrawRewardDetails(*item,offer,i,102,143);
                menu->addChild(item);
                continue;
            }
            art::Panel(*layer,{x,313},{237,214},{175,125,69,255});
            art::Panel(*layer,{x,313},{233,210},{40,23,24,246});
            DrawRewardDetails(*layer,offer,i,x,305);
            button("pick"+to_string(i),"选择  "+to_string(i+1),{x,177},212,
                   [submit,node,i](Ref*) { submit({node,ChapterAction::Choose,i}); });
        }
        button("skip","跳过奖励  S",{480,108},182,[submit,node](Ref*) { submit({node,ChapterAction::Skip}); });
    }
    return layer;
}

namespace {
using Key = EventKeyboard::KeyCode;

// Keep ownership of the same connection between battles. Stage UI callbacks
// only enqueue input; replace nodes on the following tick, outside Menu dispatch.
class StageScene final : public Scene {
public:
    explicit StageScene(std::unique_ptr<BattleSession> session) : session_(std::move(session)) {}
    bool init() override {
        if (!Scene::init() || !session_ || !session_->Chapter()) return false;
        setName("联机过场");
        auto* keys = EventListenerKeyboard::create();
        keys->onKeyPressed = [this](Key key, Event*) {
            if (closing_) return;
            if (key == Key::KEY_G || key == Key::KEY_ESCAPE) { ToggleExit(); return; }
            const auto& state = *session_->Chapter();
            if (key == Key::KEY_ENTER && (confirm_ || state.stage == Stage::Final)) { Leave(); return; }
            if (confirm_) return;
            if (key == Key::KEY_ENTER) Queue({state.node,ChapterAction::Ready});
            if (key == Key::KEY_S) Queue({state.node,ChapterAction::Skip});
            for (std::uint8_t i=0; i<3; ++i)
                if (static_cast<int>(key) == static_cast<int>(Key::KEY_1)+i)
                    Queue({state.node,ChapterAction::Choose,i});
        };
        getEventDispatcher()->addEventListenerWithSceneGraphPriority(keys,this);
        schedule([this](float) { Tick(); },0.03f,"lan-stage");
        return true;
    }

private:
    void Queue(ChapterInput input) {
        if (!closing_ && !confirm_ && !queued_ && !session_->Pending()) queued_ = input;
    }
    void Leave(const char* reason = nullptr) {
        if (closing_) return;
        closing_ = true;
        Director::getInstance()->replaceScene(CreateMainMenu(reason));
    }
    void ToggleExit() {
        if (closing_) return;
        if (session_->Chapter()->stage == Stage::Final) { Leave(); return; }
        confirm_ = !confirm_;
        queued_.reset();
        dirty_ = true;
    }
    void Refresh() {
        removeAllChildren();
        dirty_ = false;
        const auto& state = *session_->Chapter();
        if (confirm_) {
            Caption(*this,"退出会中止本轮并断开队友",{480,365},25);
            auto* menu = Menu::create();
            menu->setPosition(Vec2::ZERO);
            addChild(menu);
            for (bool quit : {false,true}) {
                auto* label = Label::createWithTTF(quit ? "确认退出  Enter" : "继续  Esc",font,22);
                auto* button = MenuItemLabel::create(label,[this,quit](Ref*) {
                    if (quit) Leave("已退出房间"); else ToggleExit();
                });
                button->setPosition(quit ? 597.f : 353.f,255);
                menu->addChild(button);
            }
            return;
        }
        if (state.stage == Stage::Battle) {
            // Guest can finish playing the last animation before the new frame arrives.
            Caption(*this,"等待主机结算    Esc 退出",{480,300},22);
            return;
        }
        auto* layer = CreateLanStageHud(state,session_->LocalActor(),
            [this](ChapterInput input) { Queue(input); },[this] { ToggleExit(); });
        if (!layer) { Leave("联机阶段数据异常"); return; }
        addChild(layer);
        if (session_->Pending()) Caption(*layer,"等待主机确认",{480,501},18);
    }
    void Tick() {
        if (closing_) return;
        if (queued_) {
            const auto error = session_->Choose(*queued_);
            queued_.reset();
            if (error != LanError::None && error != LanError::Rejected) {
                Leave(LanErrorText(error));
                return;
            }
            dirty_ = true;
        }
        const auto& state = *session_->Chapter();
        if (state.stage == Stage::Battle && session_->World().State().outcome == core::Outcome::Ongoing) {
            // If both players became ready during an exit prompt, carry the
            // prompt into battle so socket polling and disconnects keep working.
            closing_ = true;
            auto* battle = CreateBattleView(std::move(session_),confirm_);
            Director::getInstance()->replaceScene(battle ? battle : CreateMainMenu("无法打开下一场战斗"));
            return;
        }
        if (state.stage != Stage::Final) {
            const auto revision = session_->Revision();
            auto tick = session_->Poll(LanClock::now()+std::chrono::milliseconds(1));
            if (tick.error != LanError::None) { Leave(LanErrorText(tick.error)); return; }
            if (revision != session_->Revision()) {
                dirty_ = true;
                if (session_->Chapter()->stage == Stage::Final) confirm_ = false;
            }
        }
        if (dirty_) Refresh();
    }

    std::unique_ptr<BattleSession> session_;
    std::optional<ChapterInput> queued_;
    bool closing_ = false;
    bool confirm_ = false;
    bool dirty_ = true;
};
}  // namespace

Scene* CreateLanStageScene(std::unique_ptr<BattleSession> session) {
    auto* scene = new StageScene(std::move(session));
    if (!scene->init()) { delete scene; return nullptr; }
    scene->autorelease();
    return scene;
}

bool VerifyLanStageHud() {
    ChapterState state;
    state.stage = Stage::Reward;
    auto& offer = state.members[1].offer;
    offer.pending = true;
    offer.count = 3;
    for (int i=0; i<3; ++i) offer.cards[i] = core::kCharacters[1].pool[i];
    std::optional<ChapterInput> last;
    auto render = [&]() {
        return CreateLanStageHud(state,1,[&last](ChapterInput input) { last = input; },[] {});
    };
    auto find = [](Layer* layer, const char* id) -> MenuItem* {
        if (layer) for (auto* child : layer->getChildren())
            if (auto* menu = dynamic_cast<Menu*>(child))
                return dynamic_cast<MenuItem*>(menu->getChildByName(id));
        return nullptr;
    };
    auto* rewards = render();
    auto* pick = find(rewards,"pick1");
    if (!pick || !find(rewards,"skip")) return false;
    pick->activate();
    if (!last || last->action != ChapterAction::Choose || last->index != 1 || !offer.pending) return false;
    offer.pending = false;
    auto* waiting = render();
    if (!waiting || find(waiting,"ready") || find(waiting,"skip")) return false;
    state.stage = Stage::Ready;
    auto* ready = find(render(),"ready");
    if (!ready) return false;
    ready->activate();
    if (last->action != ChapterAction::Ready) return false;
    state.node = 5;
    if (!find(render(),"ready") || find(render(),"skip")) return false;
    state.node = 6;
    state.stage = Stage::Final;
    state.outcome = core::Outcome::Victory;
    auto* result = render();
    return find(result,"exit") && !find(result,"ready");
}

}  // namespace game
