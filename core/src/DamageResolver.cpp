#include "BattleModules.h"

namespace core {

namespace {

// int16_t 能表示的最大伤害值
constexpr std::int64_t kMaxDamageValue = 32767;

// 将伤害限制在 [0, 32767]
std::int32_t ClampDamage(std::int64_t value) {
    if (value <= 0)
        return 0;

    if (value > kMaxDamageValue)
        return static_cast<std::int32_t>(kMaxDamageValue);

    return static_cast<std::int32_t>(value);
}

}

// 八步伤害计算：纯函数，不修改传入对象
DamageResult DamageResolver::Compute(
    const ActorState& attacker,
    const ActorState& target,
    const EffectDef& effect) {

    DamageResult result{};

    // 1. 判断是否为伤害效果
    if (effect.verb != EffectVerb::Damage)
        return result;

    // 2. 计算基础伤害
    std::int64_t rawBase = 0;

    if (attacker.kind == ActorKind::Enemy) {
        rawBase = effect.amount;
    }
    else {
        if (effect.pct > 0) {
            if (effect.kind == DamageKind::Phys) {
                rawBase = static_cast<std::int64_t>(
                    attacker.atkPhys) * effect.pct / 100;
            }
            else if (effect.kind == DamageKind::Magic) {
                rawBase = static_cast<std::int64_t>(
                    attacker.atkMagic) * effect.pct / 100;
            }
        }
        else {
            rawBase = effect.amount;
        }
    }

    // 3. 计算角色和遗物加伤
    std::int64_t rawBonus = 0;

    if (attacker.kind == ActorKind::Player) {
        const CharacterDef& character =
            kCharacters[attacker.characterId];

        if (effect.kind == DamageKind::Phys)
            rawBonus += character.bonusPhys;
        else if (effect.kind == DamageKind::Magic)
            rawBonus += character.bonusMagic;

        for (std::uint8_t i = 0; i < attacker.relicCount; ++i) {
            const RelicDef& relic =
                kRelics[attacker.relics[i]];

            if (relic.timing == RelicTiming::Passive &&
                relic.effect.verb == EffectVerb::DamageBonus) {
                rawBonus += relic.effect.amount;
            }
        }
    }

    // 4. 限制基础伤害和加伤的合计范围
    // 保证 base + bonus 不超过 int16_t 上限
    const std::int32_t base = ClampDamage(rawBase);
    const std::int32_t unamplified =
        ClampDamage(rawBase + rawBonus);

    // bonus 保存截断后的有效加伤，保证分量之和正确
    const std::int32_t bonus = unamplified - base;

    // 5. 计算脆弱放大后的伤害
    std::int32_t amount = unamplified;

    if (target.status[
        static_cast<std::size_t>(StatusId::Vulnerable)
    ].layers > 0) {
        amount = ClampDamage(
            static_cast<std::int64_t>(unamplified) * 150 / 100
        );
    }

    // 6. 护盾吸收
    std::int32_t shieldAbsorbed = 0;

    if (target.shield < amount)
        shieldAbsorbed = target.shield;
    else
        shieldAbsorbed = amount;

    // 7. 实际掉血
    std::int32_t hpLost = 0;

    if (amount - shieldAbsorbed < target.hp)
        hpLost = amount - shieldAbsorbed;
    else
        hpLost = target.hp;

    // 8. 返回计算结果
    // 此处所有数值均已保证在 int16_t 可表示范围内
    result.base = static_cast<std::int16_t>(base);
    result.bonus = static_cast<std::int16_t>(bonus);
    result.amount = static_cast<std::int16_t>(amount);
    result.shieldAbsorbed =
        static_cast<std::int16_t>(shieldAbsorbed);
    result.hpLost = static_cast<std::int16_t>(hpLost);

    result.lethal = hpLost >= target.hp;
    result.valid = true;

    return result;
}

}  // namespace core