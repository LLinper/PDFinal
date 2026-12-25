#include "RelicBar.h"

#include <string>

#include "DemoArt.h"
#include "core/Content.h"

namespace game {
namespace {

using namespace cocos2d;

constexpr auto kFont = art::kDisplayFont;
constexpr float kCellWidth = 140.f;
constexpr float kCellHeight = 21.f;
constexpr float kGap = 2.f;

// 只描述当前内容表中的效果，不在界面层结算伤害或护盾。
std::string EffectText(const core::RelicDef& relic) {
    const auto& effect = relic.effect;
    const auto amount = std::to_string(effect.amount);
    switch (relic.timing) {
    case core::RelicTiming::Passive:
        if (effect.verb == core::EffectVerb::DamageBonus) return "伤害 +" + amount;
        break;
    case core::RelicTiming::BattleStart:
        if (effect.verb == core::EffectVerb::Shield) return "开战护盾 +" + amount;
        break;
    case core::RelicTiming::CardPlayed:
        if (effect.verb == core::EffectVerb::Shield) return "攻击牌护盾 +" + amount;
        break;
    case core::RelicTiming::TurnEnd:
        if (effect.verb == core::EffectVerb::Heal) return "回合末低血回复 +" + amount;
        if (effect.verb == core::EffectVerb::Poison) return "回合末群毒 +" + amount;
        if (effect.verb == core::EffectVerb::Damage &&
            effect.target == core::TargetKind::AllEnemies) {
            return "回合末群伤 " + amount;
        }
        break;
    }
    return "效果未知";
}

void AddText(Node& bar, const std::string& text, Vec2 left, float limit, Color3B color) {
    auto* label = Label::createWithTTF(text, kFont, 14.f);
    if (!label) return;
    label->setAnchorPoint({0.f, 0.5f});
    label->setPosition(left);
    label->setTextColor(Color4B(color));
    const float width = label->getContentSize().width;
    if (width > limit) label->setScale(limit / width);
    bar.addChild(label);
}

}  // namespace

Node* CreateRelicBar(core::ActorId owner, const core::ActorState& actor) {
    auto* bar = Node::create();
    if (!bar) return nullptr;
    bar->setName("RelicBar-" + std::to_string(owner));

    // 固定左下角为原点，由 HUD 定位。只读取有效槽位，按持有顺序从左到右排列。
    int shown = 0;
    for (std::uint8_t i = 0; i < actor.relicCount && i < core::kMaxRelics; ++i) {
        const auto id = actor.relics[i];
        if (id >= core::kRelicCount) continue;
        const auto& relic = core::kRelics[id];
        const float x = static_cast<float>(shown % 2) * (kCellWidth + kGap);
        const float y = kCellHeight / 2 + (shown < 2 ? kCellHeight + kGap : 0.f);
        art::Panel(*bar, {x + kCellWidth / 2, y}, {kCellWidth, kCellHeight});
        art::Icon(*bar,true,id,{x+11,y},20);
        AddText(*bar, relic.name, {x + 23, y}, 36.f, art::kFocus);
        AddText(*bar, EffectText(relic), {x + 62, y}, 75.f, art::kText);
        ++shown;
    }
    if (shown > 0) {
        bar->setContentSize({2 * kCellWidth + kGap, 2 * kCellHeight + kGap});
    }
    return bar;
}

}  // namespace game
