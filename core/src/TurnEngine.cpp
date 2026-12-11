// TurnEngine.cpp —— 回合五阶段推进（A 写）
//
// 本轮范围：① PlayerStart 全套（全队清盾 → 「战斗开始」遗物 → 逐个玩家回合开始
//           → 敌人刷新意图）+ ③ PlayerEnd 的阶段骨架。
// 未写：PlayerEnd 的具体结算（中毒 / 脆弱 / Regen / 遗物 / 弃牌）、EnemyTurn、
//       轮次切换、每个原子效果后的终局判定 —— 见各处 TODO(A2b)。
//
// 规则来源：docs/02 §2.1、docs/01 §3.3。
#include "BattleModules.h"

#include <cstdint>

namespace core {
namespace {

constexpr std::uint8_t kStartEnergy = 3;   // 每回合能量重置为 3（docs/02 第 73 行）
constexpr std::uint8_t kStartHand   = 5;   // 每回合抽 5 张（docs/02 第 96 行）

std::int16_t ClampShield(std::int16_t value) {
    if (value < 0) {
        return 0;
    }
    if (value > kMaxShield) {
        return kMaxShield;
    }
    return value;
}

bool Alive(const ActorState& actor) {
    return actor.hp > 0;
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

// ①.1 所有存活玩家先一起把护盾清零（不是每人跑一整遍，docs/02 第 94 行）。
void ResetTeamShield(BattleState& state, StepResult& result) {
    for (std::uint8_t i = 0; i < state.playerCount; ++i) {
        ActorState& player = state.actors[i];
        if (!Alive(player) || player.shield == 0) {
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
        if (!Alive(player)) {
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
    if (!Alive(actor)) {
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

    // TODO(B2-b)：DeckOps::Draw 现在是空桩（返回 0），手牌还是 0 张。
    //             抽牌逻辑归 B，这里只按冻结的签名调用，B 落地后自动生效。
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
    // ①.4 所有敌人算出第一招，显示意图（EnemyAI 现在是空桩，意图仍为空）。
    for (std::uint8_t i = 0; i < state.enemyCount; ++i) {
        const ActorId enemy = static_cast<ActorId>(kEnemyActorBase + i);
        if (!Alive(state.actors[enemy])) {
            continue;
        }
        EnemyAI::UpdateIntent(state, enemy, result);
    }

    state.rngState = rng.state;
    ++state.round;
    state.phase = Phase::PlayerAction;
    EmitPhase(result, state.phase, kNoActor);
}

// ③ PlayerEnd 的阶段骨架。
// TODO(A2b)：中毒 → 脆弱 −1 → Regen「回合结束」遗物 → 弃掉手牌，
//             以及「所有存活玩家都结束了 → EnemyTurn」。这两段要一起写，
//             否则会推进到没人能继续枚举的阶段。
void RunPlayerEnd(BattleState& state, StepResult& result) {
    state.phase = Phase::PlayerAction;
    EmitPhase(result, state.phase, kNoActor);
}

}  // namespace

void TurnEngine::Advance(BattleState& state, StepResult& result) {
    if (state.outcome != Outcome::Ongoing) {
        return;
    }
    switch (state.phase) {
        case Phase::PlayerStart:
            RunPlayerStart(state, result);
            break;
        case Phase::PlayerEnd:
            RunPlayerEnd(state, result);
            break;
        case Phase::PlayerAction:
        case Phase::EnemyTurn:
        case Phase::BattleOver:
        default:
            break;  // EnemyTurn 与轮次切换随 TODO(A2b) 一起写
    }
}

}  // namespace core
