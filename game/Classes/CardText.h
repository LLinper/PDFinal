#pragma once

#include <string>

#include "core/Content.h"

namespace game::cardtext {

inline const char* TargetText(core::TargetKind target) {
    switch (target) {
    case core::TargetKind::Self: return "自身";
    case core::TargetKind::SingleEnemy: return "单个敌人";
    case core::TargetKind::AllEnemies: return "全体敌人";
    case core::TargetKind::SingleAlly: return "单个友方";
    case core::TargetKind::AllAllies: return "全体友方";
    }
    return "";
}

inline std::string EffectValue(const core::EffectDef& effect) {
    if (!effect.pct) return std::to_string(effect.amount) + " 点";
    return std::string(effect.kind == core::DamageKind::Magic ? "施放者魔法攻击力的" : "施放者物理攻击力的") +
           std::to_string(effect.pct) + "%";
}

// Shared by reward cards and the in-battle pile detail pane so the wording
// cannot drift between the two places that describe the same card.
inline std::string EffectText(const core::EffectDef& effect) {
    const std::string target = TargetText(effect.target);
    const auto amount = std::to_string(effect.amount);
    const auto value = EffectValue(effect);
    switch (effect.verb) {
    case core::EffectVerb::Damage: return target + " / 基础伤害\n" + value;
    case core::EffectVerb::Shield: return target + " / 获得护盾\n" + value;
    case core::EffectVerb::Heal: return target + " / 低于半血时\n基础回复 " + value + "生命";
    case core::EffectVerb::Draw: return target + " 抽 " + amount + " 张牌";
    case core::EffectVerb::Energy: return target + " 获得 " + value + "能量";
    case core::EffectVerb::Poison: return target + " 中毒 " + amount + " 层";
    case core::EffectVerb::Vulnerable: return target + " 脆弱 " + amount + " 层";
    case core::EffectVerb::Regen: return target + " 再生 " + amount + " 层";
    case core::EffectVerb::DamageBonus: return target + " 伤害 +" + amount;
    }
    return {};
}

inline bool HasEffect(const core::CardDef& card, core::EffectVerb verb) {
    for (std::uint8_t i = 0; i < card.effectCount; ++i)
        if (card.effects[i].verb == verb) return true;
    return false;
}

inline std::string CardDetail(const core::CardDef& card) {
    std::string text;
    for (std::uint8_t i = 0; i < card.effectCount; ++i) {
        if (!text.empty()) text += "\n";
        text += EffectText(card.effects[i]);
    }
    if (card.lifestealPct > 0) {
        if (!text.empty()) text += "\n";
        text += "吸血 " + std::to_string(card.lifestealPct) + "%（按实际掉血回复）";
    }
    return text;
}

// Short, always-visible summary for the hand card. Unlike PreviewSupport this
// describes what the card does even when the current HP or energy makes it a
// no-op; the hint line above the hand shows the live result separately.
inline std::string BriefText(const core::CardDef& card, const core::CharacterDef& who) {
    std::string text;
    for (std::uint8_t i = 0; i < card.effectCount; ++i) {
        const auto& effect = card.effects[i];
        std::string part;
        const auto scaled = [&](core::DamageKind kind) {
            const std::int16_t attack = kind == core::DamageKind::Magic ? who.atkMagic : who.atkPhys;
            return effect.pct ? static_cast<int>(attack) * effect.pct / 100 : static_cast<int>(effect.amount);
        };
        switch (effect.verb) {
        case core::EffectVerb::Damage:
            part = "伤害 " + std::to_string(scaled(effect.kind));
            break;
        case core::EffectVerb::Shield:
            part = "护盾 +" + std::to_string(scaled(effect.kind));
            break;
        case core::EffectVerb::Heal:
            part = "半血以下回复 " + std::to_string(effect.amount + who.healBonus);
            break;
        case core::EffectVerb::Draw:
            part = "抽 " + std::to_string(effect.amount) + " 张";
            break;
        case core::EffectVerb::Energy:
            part = "能量 " + std::string(effect.amount >= 0 ? "+" : "") + std::to_string(effect.amount);
            break;
        case core::EffectVerb::Poison:
            part = "中毒 " + std::to_string(effect.amount);
            break;
        case core::EffectVerb::Vulnerable:
            part = "脆弱 " + std::to_string(effect.amount);
            break;
        case core::EffectVerb::Regen:
            part = "再生 " + std::to_string(effect.amount);
            break;
        case core::EffectVerb::DamageBonus:
            part = "加伤 " + std::to_string(effect.amount);
            break;
        }
        if (!part.empty()) {
            if (!text.empty()) text += "  ";
            text += part;
        }
    }
    return text.empty() ? "技能" : text;
}

}  // namespace game::cardtext
