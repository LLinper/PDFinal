// EffectResolver.cpp —— 一条 EffectDef × 一个目标 = 一次原子效果（A 写）
//
// 分工（docs/02 §2.2 与 core/README）：
//   - 伤害只有 DamageResolver::Compute 一个入口，这里只负责把结果落到状态和事件；
//   - 护盾 / 治疗 / 能量 / 抽牌 / 状态都是"不是伤害"的效果，归这里；
//   - 每个原子效果结算完立刻判终局（docs/01 §3.4），判出结果由调用方立即停。
#include "BattleModules.h"

#include <cstdint>

#include "BattleShared.h"

namespace core {

using namespace battle;

namespace {

// 攻击力 × 倍率；pct == 0 时取固定值（与伤害八步第 1 步同一条口径）。
std::int16_t ScaledAmount(const ActorState& source, const EffectDef& effect) {
    if (effect.pct > 0) {
        const std::int16_t attack =
            effect.kind == DamageKind::Magic ? source.atkMagic : source.atkPhys;
        return static_cast<std::int16_t>(static_cast<std::int32_t>(attack) * effect.pct / 100);
    }
    return effect.amount;
}

// 脆弱取最大值、不累加；中毒 / Regen 累加（docs/02 §2.4）。
void ApplyStatus(ActorState& target, ActorId who, StatusId id, std::int16_t layers,
                 bool takeMax, StepResult& result) {
    if (layers <= 0) {
        return;
    }
    std::int16_t& current = Layers(target, id);
    const std::int16_t before = current;
    if (takeMax) {
        current = layers > before ? ClampLayers(layers) : before;
    } else {
        current = ClampLayers(static_cast<std::int16_t>(before + layers));
    }
    if (current != before) {
        if (Event* event = Emit(result, EventType::StatusApplied, who, who)) {
            event->status = id;
            event->amount = static_cast<std::int16_t>(current - before);
        }
    }
}

}  // namespace

void EffectResolver::Apply(BattleState& state, ActorId source, ActorId target,
                           const EffectDef& effect, StepResult& result,
                           std::int8_t lifestealPct) {
    // 结算前已经倒下：跳过，不报错、不发事件、不消耗任何东西（docs/01 §3.4 第 3 条）
    if (!Alive(state, target)) {
        return;
    }
    ActorState& to = state.actors[target];

    switch (effect.verb) {
        case EffectVerb::Damage: {
            const DamageResult damage = DamageResolver::Compute(state.actors[source], to, effect);
            if (damage.valid) {
                to.shield = ClampShield(static_cast<std::int16_t>(to.shield - damage.shieldAbsorbed));
                to.hp = static_cast<std::int16_t>(to.hp - damage.hpLost);
                if (Event* event = Emit(result, EventType::Damage, source, target)) {
                    event->amount = damage.amount;
                    event->amountBase = damage.base;
                    event->amountBonus = damage.bonus;
                    event->amountAmp = damage.amp();
                    event->shieldAbsorbed = damage.shieldAbsorbed;
                    event->hpLost = damage.hpLost;
                }
                // 吸血按 hpLost 结算，属于同一次原子效果（docs/01 §3.4 第 6 条）
                if (lifestealPct > 0 && damage.hpLost > 0) {
                    const std::int16_t heal = static_cast<std::int16_t>(
                        static_cast<std::int32_t>(damage.hpLost) * lifestealPct / 100);
                    HealActor(state.actors[source], source, heal, result);
                }
                if (to.hp <= 0) {
                    DownActor(state, target, result);
                }
            }
            break;
        }
        case EffectVerb::Shield:
            AddShield(to, target, ScaledAmount(state.actors[source], effect), result);
            break;
        case EffectVerb::Heal: {
            if (static_cast<std::int32_t>(to.hp) * 2 >= to.maxHp) {
                break;  // 治疗只在血量低于 50% 时生效（docs/02 §2.4）
            }
            std::int16_t amount = effect.amount;
            const ActorState& from = state.actors[source];
            if (from.kind == ActorKind::Player && from.characterId < kCharacterCount) {
                amount = static_cast<std::int16_t>(amount + kCharacters[from.characterId].healBonus);
            }
            HealActor(to, target, amount, result);
            break;
        }
        case EffectVerb::Draw: {
            if (!IsPlayerActor(state, target) || effect.amount <= 0) {
                break;
            }
            Rng rng{state.rngState};  // 唯一随机源随快照走
            const std::uint8_t handBefore = to.handCount;
            const std::uint8_t drawn =
                DeckOps::Draw(to, rng, static_cast<std::uint8_t>(effect.amount));
            state.rngState = rng.state;
            for (std::uint8_t k = 0; k < drawn; ++k) {
                const std::uint8_t slot = static_cast<std::uint8_t>(handBefore + k);
                if (Event* event = Emit(result, EventType::CardMoved, target, target)) {
                    event->card = to.hand[slot];
                    event->index = slot;
                    event->amount = 1;
                    event->movedToDiscard = false;
                }
            }
            break;
        }
        case EffectVerb::Energy: {
            const std::int16_t before = to.energy;
            std::int16_t next = static_cast<std::int16_t>(to.energy + effect.amount);
            if (next < 0) {
                next = 0;
            }
            if (next > kMaxEnergy) {
                next = kMaxEnergy;  // 上限 5，蓄能卡顶到头就截断（docs/02 §2.5）
            }
            to.energy = next;
            if (next != before) {
                if (Event* event = Emit(result, EventType::EnergyChanged, target, target)) {
                    event->amount = static_cast<std::int16_t>(next - before);
                    event->index = static_cast<std::uint8_t>(next);
                }
            }
            break;
        }
        case EffectVerb::Poison:
            ApplyStatus(to, target, StatusId::Poison, effect.amount, false, result);
            break;
        case EffectVerb::Vulnerable:
            ApplyStatus(to, target, StatusId::Vulnerable, effect.amount, true, result);
            break;
        case EffectVerb::Regen:
            ApplyStatus(to, target, StatusId::Regen, effect.amount, false, result);
            break;
        case EffectVerb::DamageBonus:
            break;  // 只进伤害八步第 2 步，不单独结算
    }

    TurnEngine::SettleOutcome(state, result);  // 每个原子效果后判一次
}

SupportPreview EffectResolver::PreviewSupport(const BattleState& state, ActorId caster,
                                              const CardDef& card, ActorId target,
                                              ActorId beneficiary) {
    SupportPreview preview;
    // 受益者必须是施放者的己方存活角色（卡面只给己方看这些数）
    if (!Alive(state, beneficiary) || !SameSide(state, caster, beneficiary)) {
        return preview;
    }
    const ActorState& who = state.actors[beneficiary];
    const ActorState& from = state.actors[caster];

    // 出不起费的牌根本出不了（`World::Step` 会先回 `NotEnoughEnergy`），预览一律无效。
    // 不挡的话，能量不足时「蓄能」照样显示"回 2"，界面会把它显示成能打（复核意见 6）。
    if (state.actors[caster].energy < card.cost) {
        return preview;
    }

    // 出牌顺序是「先扣费、再结算效果」（World::Step），所以能量预览的基线也要先扣费：
    // 满能量时「蓄能」（1 费 +2）实际是 5 → 4 → 5，回 1 点；不扣费会算成回 0，
    // 把这张牌显示成废牌（审核复核意见 4）。
    std::int16_t energyCursor =
        (beneficiary == caster)
            ? static_cast<std::int16_t>(who.energy - card.cost)
            : who.energy;
    if (energyCursor < 0) {
        energyCursor = 0;
    }

    for (std::uint8_t i = 0; i < card.effectCount; ++i) {
        const EffectDef& effect = card.effects[i];

        // 这条效果会不会落在 beneficiary 身上
        switch (effect.target) {
            case TargetKind::Self:
                if (beneficiary != caster) {
                    continue;
                }
                break;
            case TargetKind::SingleAlly:
                if (target != beneficiary) {
                    continue;
                }
                break;
            case TargetKind::AllAllies:
                break;
            default:
                continue;  // 打敌人的效果不算支援
        }

        switch (effect.verb) {
            case EffectVerb::Heal:
                if (static_cast<std::int32_t>(who.hp) * 2 >= who.maxHp) {
                    continue;  // 满一半以上治疗不生效
                }
                {
                    std::int16_t amount = effect.amount;
                    if (from.kind == ActorKind::Player && from.characterId < kCharacterCount) {
                        amount = static_cast<std::int16_t>(
                            amount + kCharacters[from.characterId].healBonus);
                    }
                    const std::int16_t room = static_cast<std::int16_t>(who.maxHp - who.hp);
                    preview.heal = static_cast<std::int16_t>(
                        preview.heal + (amount < room ? amount : room));
                }
                break;
            case EffectVerb::Shield: {
                const std::int16_t amount = ScaledAmount(from, effect);
                const std::int16_t room = static_cast<std::int16_t>(kMaxShield - who.shield);
                const std::int16_t add = amount < room ? amount : room;
                preview.shield = static_cast<std::int16_t>(preview.shield + (add > 0 ? add : 0));
                break;
            }
            case EffectVerb::Energy: {
                std::int16_t next = static_cast<std::int16_t>(energyCursor + effect.amount);
                if (next < 0) {
                    next = 0;
                }
                if (next > kMaxEnergy) {
                    next = kMaxEnergy;  // 预览与实际结算同一口径
                }
                preview.energy = static_cast<std::int16_t>(preview.energy + (next - energyCursor));
                energyCursor = next;
                break;
            }
            case EffectVerb::Draw: {
                if (!IsPlayerActor(state, beneficiary) || effect.amount <= 0) {
                    break;
                }
                const std::uint8_t room = static_cast<std::uint8_t>(kMaxHand - who.handCount);
                const std::uint16_t pile = static_cast<std::uint16_t>(who.drawCount + who.discardCount);
                std::uint16_t want = static_cast<std::uint16_t>(effect.amount);
                if (want > room) {
                    want = room;
                }
                if (want > pile) {
                    want = pile;
                }
                preview.draw = static_cast<std::uint8_t>(preview.draw + want);
                break;
            }
            default:
                break;
        }
    }

    preview.valid = preview.heal > 0 || preview.shield > 0 || preview.energy != 0 ||
                    preview.draw > 0;
    return preview;
}

}  // namespace core
