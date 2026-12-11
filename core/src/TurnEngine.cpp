// TurnEngine.cpp —— 回合五阶段推进（A 写）
//
// 五阶段（docs/02 §2.1）：① PlayerStart ② PlayerAction ③ 单人 PlayerEnd
// ④ EnemyTurn ⑤ 判断。② 是唯一能接命令的阶段，其余都由 Advance 推。
//
// 仍缺（见各处 TODO）：PlayerEnd 里「回合结束」遗物要等 EffectResolver::Apply，
// 敌人意图要等 EnemyAI::UpdateIntent，伤害要等 DamageResolver::Compute。
#include "BattleModules.h"

#include <cstdint>

namespace core {
namespace {

constexpr std::uint8_t kStartEnergy = 3;   // 每回合能量重置为 3（docs/02 第 73 行）
constexpr std::uint8_t kStartHand   = 5;   // 每回合抽 5 张（docs/02 第 96 行）

constexpr std::int16_t kPoisonDamagePerLayer = 2;  // docs/02 §2.3
constexpr std::int16_t kRegenHeal            = 3;  // docs/02 §2.4

std::int16_t ClampShield(std::int16_t value) {
    if (value < 0) {
        return 0;
    }
    if (value > kMaxShield) {
        return kMaxShield;
    }
    return value;
}

bool IsPlayerActor(const BattleState& state, ActorId actor) {
    return actor < state.playerCount;
}

// 敌人槽位从 kEnemyActorBase 起，actorCount 是"数量"不是上界，不能拿它当循环条件。
bool IsActorSlot(const BattleState& state, ActorId actor) {
    return IsPlayerActor(state, actor) ||
           (actor >= kEnemyActorBase &&
            actor < static_cast<ActorId>(kEnemyActorBase + state.enemyCount));
}

bool Alive(const BattleState& state, ActorId actor) {
    return IsActorSlot(state, actor) && state.actors[actor].hp > 0;
}

bool SameSide(const BattleState& state, ActorId left, ActorId right) {
    return IsPlayerActor(state, left) == IsPlayerActor(state, right);
}

std::int16_t& Layers(ActorState& actor, StatusId id) {
    return actor.status[static_cast<std::uint8_t>(id)].layers;
}

// 事件满了不静默丢：记 EventOverflow 让调用方看得见（docs/01 §4）。
Event* Emit(StepResult& result, EventType type, ActorId source, ActorId target) {
    if (result.eventCount >= kMaxEventsPerStep) {
        result.code = StepCode::EventOverflow;
        return nullptr;
    }
    Event& event = result.events[result.eventCount];
    ++result.eventCount;
    event = Event{};
    event.type = type;
    event.source = source;
    event.target = target;
    return &event;
}

void EmitPhase(StepResult& result, Phase phase, ActorId source) {
    if (Event* event = Emit(result, EventType::PhaseChanged, source, kNoActor)) {
        event->phase = phase;
    }
}

void AddShield(ActorState& actor, ActorId owner, std::int16_t amount, StepResult& result) {
    if (amount == 0) {
        return;
    }
    const std::int16_t before = actor.shield;
    actor.shield = ClampShield(static_cast<std::int16_t>(actor.shield + amount));
    if (Event* event = Emit(result, EventType::ShieldChanged, owner, owner)) {
        event->amount = static_cast<std::int16_t>(actor.shield - before);
    }
}

void HealActor(ActorState& actor, ActorId owner, std::int16_t amount, StepResult& result) {
    if (amount <= 0) {
        return;
    }
    const std::int16_t room = static_cast<std::int16_t>(actor.maxHp - actor.hp);
    const std::int16_t healed = amount < room ? amount : room;
    if (healed <= 0) {
        return;
    }
    actor.hp = static_cast<std::int16_t>(actor.hp + healed);
    if (Event* event = Emit(result, EventType::Heal, owner, owner)) {
        event->amount = healed;
    }
}

// 倒下：玩家退出战斗（手牌弃掉、不再行动），敌人不再行动（docs/01 §3.4 第 4、5 条）。
void DownActor(BattleState& state, ActorId index, StepResult& result) {
    ActorState& actor = state.actors[index];
    if (actor.kind == ActorKind::Player) {
        DeckOps::DiscardHand(actor);
        actor.hasEndedTurn = true;
    }
    if (Event* event = Emit(result, EventType::ActorDowned, kNoActor, index)) {
        event->amount = actor.hp;
    }
}

// 中毒 / 遗物直伤这种"不走伤害八步"的掉血：护盾照常挡，脆弱不放大（docs/02 §2.3）。
void DealRawDamage(BattleState& state, ActorId target, std::int16_t amount, StepResult& result) {
    if (amount <= 0 || !Alive(state, target)) {
        return;
    }
    ActorState& actor = state.actors[target];
    const std::int16_t absorbed = amount < actor.shield ? amount : actor.shield;
    actor.shield = static_cast<std::int16_t>(actor.shield - absorbed);
    const std::int16_t remaining = static_cast<std::int16_t>(amount - absorbed);
    const std::int16_t hpLost = remaining < actor.hp ? remaining : actor.hp;
    actor.hp = static_cast<std::int16_t>(actor.hp - hpLost);
    if (Event* event = Emit(result, EventType::Damage, kNoActor, target)) {
        event->amount = amount;
        event->amountBase = amount;
        event->amountBonus = 0;
        event->amountAmp = 0;
        event->shieldAbsorbed = absorbed;
        event->hpLost = hpLost;
    }
    if (actor.hp <= 0) {
        DownActor(state, target, result);
    }
}

// TargetKind → 具体 ActorId。群伤按下标从小到大，顺序固定（docs/01 §3.4 第 8 条）。
// chosen 是玩家 / 敌人 AI 选中的那一个，只对 Single* 有意义。
std::uint8_t ExpandTargets(const BattleState& state, ActorId source, TargetKind kind,
                           ActorId chosen, ActorId out[kMaxActors]) {
    std::uint8_t count = 0;
    switch (kind) {
        case TargetKind::Self:
            out[count++] = source;
            break;
        case TargetKind::SingleEnemy:
            if (Alive(state, chosen) && !SameSide(state, source, chosen)) {
                out[count++] = chosen;
            }
            break;
        case TargetKind::SingleAlly:
            if (Alive(state, chosen) && SameSide(state, source, chosen)) {
                out[count++] = chosen;
            }
            break;
        case TargetKind::AllEnemies:
        case TargetKind::AllAllies: {
            const bool wantAlly = kind == TargetKind::AllAllies;
            for (std::uint8_t i = 0; i < state.playerCount; ++i) {
                const ActorId slot = static_cast<ActorId>(kPlayerActorBase + i);
                if (Alive(state, slot) && SameSide(state, source, slot) == wantAlly) {
                    out[count++] = slot;
                }
            }
            for (std::uint8_t i = 0; i < state.enemyCount; ++i) {
                const ActorId slot = static_cast<ActorId>(kEnemyActorBase + i);
                if (Alive(state, slot) && SameSide(state, source, slot) == wantAlly) {
                    out[count++] = slot;
                }
            }
            break;
        }
    }
    return count;
}

// ①.1 所有存活玩家先一起把护盾清零（不是每人跑一整遍，docs/02 第 94 行）。
void ResetTeamShield(BattleState& state, StepResult& result) {
    for (std::uint8_t i = 0; i < state.playerCount; ++i) {
        ActorState& player = state.actors[i];
        if (!Alive(state, i) || player.shield == 0) {
            continue;
        }
        const std::int16_t cleared = player.shield;
        player.shield = 0;
        if (Event* event = Emit(result, EventType::ShieldCleared, i, i)) {
            event->amount = cleared;
        }
    }
}

// ①.2 仅第 1 回合：「战斗开始」遗物只给持有者自己加盾。
// 必须在全队清盾之后，否则开场送的盾会被自己的清零抹掉。
void ApplyBattleStartRelics(BattleState& state, StepResult& result) {
    for (std::uint8_t i = 0; i < state.playerCount; ++i) {
        ActorState& player = state.actors[i];
        if (!Alive(state, i)) {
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
            AddShield(player, i, relic.effect.amount, result);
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
    //       抽牌归 DeckOps，这里只按冻结的签名调用。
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
        StartOnePlayer(state, i, rng, result);
    }
    // ①.4 所有敌人算出第一招，显示意图（意图要等 EnemyAI）。
    for (std::uint8_t i = 0; i < state.enemyCount; ++i) {
        const ActorId enemy = static_cast<ActorId>(kEnemyActorBase + i);
        if (!Alive(state, enemy)) {
            continue;
        }
        EnemyAI::UpdateIntent(state, enemy, result);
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
            const IntentDef& intent = kIntents[actor.intent];
            for (std::uint8_t e = 0; e < intent.effectCount; ++e) {
                const EffectDef& effect = intent.effects[e];
                const std::uint8_t count =
                    ExpandTargets(state, enemy, effect.target, actor.intentTarget, targets);
                for (std::uint8_t t = 0; t < count; ++t) {
                    EffectResolver::Apply(state, enemy, targets[t], effect, result);
                    if (TurnEngine::SettleOutcome(state, result)) {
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

        EnemyAI::UpdateIntent(state, enemy, result);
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
        if (Alive(state, player)) {
            --Layers(actor, StatusId::Poison);
        }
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
            EffectResolver::Apply(state, player, targets[t], relic.effect, result);
            if (SettleOutcome(state, result)) {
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
                    if (Alive(state, i) && !state.actors[i].hasEndedTurn) {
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
