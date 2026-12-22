#include "LanStageHud.h"
#include "DemoArt.h"

#include <string>

namespace game {
namespace {

using namespace cocos2d;
using namespace net;
using std::to_string;
constexpr auto font = "fonts/NotoSansSC-Regular.otf";

void Caption(Node& layer, const std::string& text, Vec2 point, int size) {
    auto* label = Label::createWithTTF(text,font,static_cast<float>(size));
    label->setTextColor(Color4B(art::kText));
    label->setPosition(point);
    layer.addChild(label);
}

}  // namespace

Layer* CreateLanStageHud(const ChapterState& state, core::ActorId me,
                         std::function<void(ChapterInput)> submit, std::function<void()> requestExit) {
    if (me >= 2 || state.node > 6 || !submit || !requestExit || state.stage == Stage::Battle)
        return nullptr;
    const auto& self = state.members[me];
    auto* layer = LayerColor::create({17,12,18,238},960,600);
    auto* menu = Menu::create();
    menu->setPosition(Vec2::ZERO);
    layer->addChild(menu,1);
    auto button = [&](const std::string& id, const std::string& text, Vec2 at, float width,
                      const ccMenuCallback& callback) {
        art::Panel(*layer, at, {width,50}, {108,57,33,255});
        auto* label = Label::createWithTTF(text,font,20);
        label->setTextColor(Color4B(art::kFocus));
        auto* item = MenuItemLabel::create(label,callback);
        item->setName(id);
        item->setPosition(at);
        menu->addChild(item);
    };
    Caption(*layer,"第 " + to_string(state.node+1) + " / 7 站",{480,546},23);
    button("exit",state.stage == Stage::Final ? "返回菜单" : "退出房间",{875,555},134,
           [requestExit](Ref*) { requestExit(); });
    const auto node = state.node;
    if (state.stage == Stage::Final) {
        Caption(*layer,state.outcome == core::Outcome::Victory ? "团队胜利" : "团队战败",{480,412},40);
        Caption(*layer,"累计回合  " + to_string(state.rounds),{480,331},23);
        Caption(*layer,"我的生命  " + to_string(self.setup.hp) + "       队友生命  " +
                to_string(state.members[1-me].setup.hp),{480,265},21);
    } else if (state.stage == Stage::Ready) {
        Caption(*layer,node == 5 ? "营火休整完成" : "本节点完成",{480,421},32);
        Caption(*layer,"当前生命  " + to_string(self.setup.hp),{480,355},21);
        if (!self.ready) {
            button("ready","进入下一关",{480,243},236,[submit,node](Ref*) { submit({node,ChapterAction::Ready}); });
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
        Caption(*layer,chest ? "选择一件遗物" : "选择一张卡牌",{480,430},32);
        for (std::uint8_t i=0; i<offer.count; ++i) {
            if (chest ? offer.relics[i] >= core::kRelicCount : offer.cards[i] >= core::kCardCount)
                return nullptr;
            const auto name = chest ? core::kRelics[offer.relics[i]].name : core::kCards[offer.cards[i]].name;
            button("pick"+to_string(i),name,{230.f+250*i,310},212,
                   [submit,node,i](Ref*) { submit({node,ChapterAction::Choose,i}); });
        }
        button("skip","跳过奖励",{480,179},182,[submit,node](Ref*) { submit({node,ChapterAction::Skip}); });
    }
    return layer;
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
    state.node = 6;
    state.stage = Stage::Final;
    state.outcome = core::Outcome::Victory;
    auto* result = render();
    return find(result,"exit") && !find(result,"ready");
}

}  // namespace game
