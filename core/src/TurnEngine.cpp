// TurnEngine.cpp —— 回合五阶段推进（A 写）
//
// 五阶段（docs/02 §2.1）：① PlayerStart ② PlayerAction ③ 单人 PlayerEnd
// ④ EnemyTurn ⑤ 判断。② 是唯一能接命令的阶段，其余都由 Advance 推。
//
// 伤害八步本体在 DamageResolver::Compute（组员实现）：敌人意图与卡牌都走它；
// 「回合结束」遗物伤害是直伤，走 DealRawDamage，不经过八步（docs/02 §2.7）。
#include "BattleModules.h"

#include <cstdint>

#include "BattleShared.h"

namespace core {

using namespace battle;

namespace {

constexpr std::uint8_t kStartEnergy = 3;   // 每回合能量重置为 3（docs/02 第 73 行）
constexpr std::uint8_t kStartHand   = 5;   // 每回合抽 5 张（docs/02 第 96 行）

constexpr std::int16_t kPoisonDamagePerLayer = 2;  // docs/02 §2.3
constexpr std::int16_t kRegenHeal            = 3;  // docs/02 §2.4

// ①.1 所有存活玩家先一起把护盾清零（不是每人跑一整遍，docs/02 第 94 行）。
void ResetTeamShield(BattleState& state, StepResult& result) {
    for (std::uint8_t i = 0; i < state.playerCount; ++i) {
        const ActorId slot = static_cast<ActorId>(kPlayerActorBase + i);
        ActorState& player = state.actors[slot];
        if (!Alive(state, slot) || player.shield == 0) {
            continue;
        }
        const std::int16_t cleared = player.shield;
        player.shield = 0;
        if (Event* event = Emit(result, EventType::ShieldCleared, slot, slot)) {
            event->amount = cleared;
        }
    }
}

// ①.2 仅第 1 回合：「战斗开始」遗物只给持有者自己加盾。
// 必须在全队清盾之后，否则开场送的盾会被自己的清零抹掉。
void ApplyBattleStartRelics(BattleState& state, StepResult& result) {
    for (std::uint8_t i = 0; i < state.playerCount; ++i) {
        const ActorId slot = static_cast<ActorId>(kPlayerActorBase + i);
        ActorState& player = state.actors[slot];
        if (!Alive(state, slot)) {
            continue;
        }
        for (std::uint8_t r = 0; r < player.relicCount; ++r) {
            const RelicId relicId = player.relics[r];
            if (relicId >= kRelicCount) {
                continue;
            }
            const RelicDef& relic = kRelics[relicId];
            if (relic.timing != RelicTiming::BattleStart) {
                continue;
            }
            if (relic.effect.verb != EffectVerb::Shield) {
                continue;
            }
            AddShield(player, slot, relic.effect.amount, result);
        }
    }
    state.battleStartApplied = true;
}

// ①.3 单个玩家的回合开始：回合开始效果（守卫 +3）→ 能量重置为 3 → 抽 5 张。
void StartOnePlayer(BattleState& state, ActorId index, Rng& rng, StepResult& result) {
    ActorState& actor = state.actors[index];
    if (!Alive(state, index)) {
        return;
    }

    actor.hasEndedTurn = false;

    if (actor.characterId < kCharacterCount) {
        const CharacterDef& def = kCharacters[actor.characterId];
        AddShield(actor, index, def.turnStartShield, result);  // 守卫每回合 +3
    }

    const std::int16_t energyBefore = actor.energy;
    actor.energy = kStartEnergy;
    if (Event* event = Emit(result, EventType::EnergyChanged, index, index)) {
        event->amount = static_cast<std::int16_t>(actor.energy - energyBefore);
        event->index = static_cast<std::uint8_t>(actor.energy);  // index = 能量剩余
    }

    // TODO: DeckOps::Draw 现在是空桩（返回 0），手牌还是 0 张。
    const std::uint8_t handBefore = actor.handCount;
    const std::uint8_t drawn = DeckOps::Draw(actor, rng, kStartHand);
    for (std::uint8_t k = 0; k < drawn; ++k) {
        const std::uint8_t slot = static_cast<std::uint8_t>(handBefore + k);
        if (Event* event = Emit(result, EventType::CardMoved, index, index)) {
            event->card = actor.hand[slot];
            event->index = slot;
            event->amount = 1;
            event->movedToDiscard = false;
        }
    }
}

// ① PlayerStart 全套。顺序不能改（docs/02 §2.1 那三条注解）。
void RunPlayerStart(BattleState& state, StepResult& result) {
    Rng rng{state.rngState};  // 整段 PlayerStart 共用一条随机流，最后写回快照

    ResetTeamShield(state, result);
    if (!state.battleStartApplied) {
        ApplyBattleStartRelics(state, result);
    }
    for (std::uint8_t i = 0; i < state.playerCount; ++i) {
        StartOnePlayer(state, static_cast<ActorId>(kPlayerActorBase + i), rng, result);
    }
    // ①.4 还没有意图的敌人先算一招：第 1 回合的第一招就在这里出。
    //       之后每轮的下一招在敌人回合结束（④）就算好了，这里不能重复推进序列。
    for (std::uint8_t i = 0; i < state.enemyCount; ++i) {
        const ActorId enemy = static_cast<ActorId>(kEnemyActorBase + i);
        if (!Alive(state, enemy)) {
            continue;
        }
        if (state.actors[enemy].intentTarget == kNoActor) {
            EnemyAI::UpdateIntent(state, enemy, result);
        }
    }

    state.rngState = rng.state;
    ++state.round;
    state.phase = Phase::PlayerAction;
    EmitPhase(result, state.phase, kNoActor);
}

// ④ 敌人回合：该敌人护盾清零 → 按意图执行 → 中毒结算 → 选下一招。
// 玩家全灭时立刻失败，后面的敌人和效果全部取消（docs/01 §3.4 第 7 条）。
void RunEnemyTurn(BattleState& state, StepResult& result) {
    ActorId targets[kMaxActors]{};

    for (std::uint8_t i = 0; i < state.enemyCount; ++i) {
        const ActorId enemy = static_cast<ActorId>(kEnemyActorBase + i);
        ActorState& actor = state.actors[enemy];
        if (!Alive(state, enemy)) {
            continue;
        }

        if (actor.shield != 0) {
            const std::int16_t cleared = actor.shield;
            actor.shield = 0;
            if (Event* event = Emit(result, EventType::ShieldCleared, enemy, enemy)) {
                event->amount = cleared;
            }
        }

        if (actor.intent < kIntentCount) {
            // 意图指的那名玩家已经倒下 → 在存活玩家里重选一个再出手，
            // 不能让这一招静默落空（docs/02 §2.8「目标死了」）。
            // 重选也要摇号，和 EnemyAI 用同一条随机流（docs/01 §9 用点 5）。
            if (!Alive(state, actor.intentTarget)) {
                actor.intentTarget = PickRandomLivingPlayer(state);
            }
            const IntentDef& intent = kIntents[actor.intent];
            for (std::uint8_t e = 0; e < intent.effectCount; ++e) {
                const EffectDef& effect = intent.effects[e];
                const std::uint8_t count =
                    ExpandTargets(state, enemy, effect.target, actor.intentTarget, targets);
                for (std::uint8_t t = 0; t < count; ++t) {
                    EffectResolver::Apply(state, enemy, targets[t], effect, result);
                    if (state.outcome != Outcome::Ongoing) {
                        return;
                    }
                }
            }
        }

        const std::int16_t poison = Layers(actor, StatusId::Poison);
        if (poison > 0) {
            DealRawDamage(state, enemy, static_cast<std::int16_t>(poison * kPoisonDamagePerLayer),
                          result);
            if (Alive(state, enemy)) {
                --Layers(actor, StatusId::Poison);
            }
            if (TurnEngine::SettleOutcome(state, result)) {
                return;
            }
        }

        // 出手的敌人死了（中毒把自己毒死）：它的意图作废，不推进、也不消耗随机数
        // （docs/02 §2.8「出手的敌人死了」）。
        if (Alive(state, enemy)) {
            EnemyAI::UpdateIntent(state, enemy, result);
        }
    }

    state.phase = Phase::PlayerStart;
    EmitPhase(result, state.phase, kNoActor);
}

}  // namespace

void TurnEngine::EndPlayerTurn(BattleState& state, ActorId player, StepResult& result) {
    ActorState& actor = state.actors[player];

    // 已经倒下的人跳过整段 ③：不结算中毒、不回血、不触发遗物（docs/02 第 121 行）。
    if (!Alive(state, player)) {
        actor.hasEndedTurn = true;
        state.phase = Phase::PlayerEnd;
        return;
    }

    // 中毒：每层 2 点，护盾可挡，脆弱不放大（docs/02 §2.3）
    const std::int16_t poison = Layers(actor, StatusId::Poison);
    if (poison > 0) {
        DealRawDamage(state, player, static_cast<std::int16_t>(poison * kPoisonDamagePerLayer),
                      result);
        if (SettleOutcome(state, result)) {
            return;  // 判出结果立即停，后面的结算不再做
        }
        if (!Alive(state, player)) {
            // 中毒把自己毒死：Regen / 遗物 / 弃牌都不做，交给 Advance 决定下一步
            state.phase = Phase::PlayerEnd;
            return;
        }
        --Layers(actor, StatusId::Poison);
    }

    // 脆弱 −1（取最大值叠加，回合结束 −1；docs/02 §2.4）
    if (Layers(actor, StatusId::Vulnerable) > 0) {
        --Layers(actor, StatusId::Vulnerable);
    }

    // Regen：血量低于 50% 时消耗 1 层回 3 点
    std::int16_t& regen = Layers(actor, StatusId::Regen);
    if (regen > 0 && static_cast<std::int32_t>(actor.hp) * 2 < actor.maxHp) {
        HealActor(actor, player, kRegenHeal, result);
        --regen;
    }

    // 「回合结束」遗物：按人各自触发一次（docs/02 第 280 行）
    ActorId targets[kMaxActors]{};
    for (std::uint8_t r = 0; r < actor.relicCount; ++r) {
        const RelicId relicId = actor.relics[r];
        if (relicId >= kRelicCount) {
            continue;
        }
        const RelicDef& relic = kRelics[relicId];
        if (relic.timing != RelicTiming::TurnEnd) {
            continue;
        }
        const std::uint8_t count =
            ExpandTargets(state, player, relic.effect.target, kNoActor, targets);
        for (std::uint8_t t = 0; t < count; ++t) {
            // 遗物伤害是"直伤"：不走伤害八步，所以吃不到战意 / 角色加成，也不被脆弱放大
            // （docs/02 §2.7「对全体敌人造成 3 点直伤」）。走 Apply 会变成 (3+2)×1.5。
            if (relic.effect.verb == EffectVerb::Damage) {
                DealRawDamage(state, targets[t], relic.effect.amount, result, player);
                if (SettleOutcome(state, result)) {
                    return;
                }
                continue;
            }
            EffectResolver::Apply(state, player, targets[t], relic.effect, result);
            if (state.outcome != Outcome::Ongoing) {
                return;
            }
        }
    }

    DeckOps::DiscardHand(actor);
    actor.hasEndedTurn = true;
    state.phase = Phase::PlayerEnd;
}

bool TurnEngine::SettleOutcome(BattleState& state, StepResult& result) {
    if (state.outcome != Outcome::Ongoing) {
        return true;
    }

    std::uint8_t livingPlayers = 0;
    std::uint8_t livingEnemies = 0;
    for (std::uint8_t i = 0; i < state.playerCount; ++i) {
        if (Alive(state, static_cast<ActorId>(kPlayerActorBase + i))) {
            ++livingPlayers;
        }
    }
    for (std::uint8_t i = 0; i < state.enemyCount; ++i) {
        if (Alive(state, static_cast<ActorId>(kEnemyActorBase + i))) {
            ++livingEnemies;
        }
    }

    if (livingPlayers > 0 && livingEnemies > 0) {
        return false;
    }
    // 同时成立按失败算（docs/01 §3.4 第 1 条）
    state.outcome = livingPlayers == 0 ? Outcome::Defeat : Outcome::Victory;
    state.phase = Phase::BattleOver;
    EmitPhase(result, state.phase, kNoActor);
    return true;
}

void TurnEngine::Advance(BattleState& state, StepResult& result) {
    // 一次 Step 可能连跨多个阶段；阶段只往后走，所以最多绕一圈。
    for (int guard = 0; guard < 8; ++guard) {
        if (SettleOutcome(state, result)) {
            return;
        }

        switch (state.phase) {
            case Phase::PlayerStart:
                RunPlayerStart(state, result);
                break;
            case Phase::PlayerEnd: {
                bool allEnded = true;
                for (std::uint8_t i = 0; i < state.playerCount; ++i) {
                    const ActorId slot = static_cast<ActorId>(kPlayerActorBase + i);
                    if (Alive(state, slot) && !state.actors[slot].hasEndedTurn) {
                        allEnded = false;
                        break;
                    }
                }
                if (allEnded) {
                    state.phase = Phase::EnemyTurn;
                    EmitPhase(result, state.phase, kNoActor);
                } else {
                    state.phase = Phase::PlayerAction;  // 另一个人还能继续出牌
                    EmitPhase(result, state.phase, kNoActor);
                }
                break;
            }
            case Phase::EnemyTurn:
                RunEnemyTurn(state, result);
                break;
            case Phase::PlayerAction:
            case Phase::BattleOver:
                return;  // 能接命令了，停
        }
    }
}

}  // namespace core
