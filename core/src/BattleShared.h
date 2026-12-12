// BattleShared.h —— 战斗内部共用的小工具（A 维护，只给 core/src 用）
//
// 这里放"三个 A 模块都要用、但又不属于任何一条规则"的东西：槽位判断、存活性、
// 目标展开、事件写入、护盾 / 治疗 / 掉血 / 倒下的原子操作。
// 放头里是为了让 TurnEngine / EffectResolver / World 用**同一份**实现，
// 不允许各写一份——"显示 8 实际打 7"就是从这类复制开始的。
//
// 注意：这里没有随机数调用。Rng 只从外面传进来，实现归 DeckOps.cpp。
#pragma once

#include <cstdint>

#include "BattleModules.h"

namespace core {
namespace battle {

// actorCount 是"数量"不是上界：玩家位 [0, playerCount)，敌人位 [kEnemyActorBase, +enemyCount)。
inline bool IsPlayerActor(const BattleState& state, ActorId actor) {
    return actor < state.playerCount;
}

inline bool IsEnemyActor(const BattleState& state, ActorId actor) {
    return actor >= kEnemyActorBase &&
           actor < static_cast<ActorId>(kEnemyActorBase + state.enemyCount);
}

inline bool IsActorSlot(const BattleState& state, ActorId actor) {
    return IsPlayerActor(state, actor) || IsEnemyActor(state, actor);
}

inline bool Alive(const BattleState& state, ActorId actor) {
    return IsActorSlot(state, actor) && state.actors[actor].hp > 0;
}

inline bool SameSide(const BattleState& state, ActorId left, ActorId right) {
    return IsPlayerActor(state, left) == IsPlayerActor(state, right);
}

inline std::int16_t ClampShield(std::int16_t value) {
    if (value < 0) {
        return 0;
    }
    return value > kMaxShield ? kMaxShield : value;
}

inline std::int16_t ClampLayers(std::int16_t value) {
    if (value < 0) {
        return 0;
    }
    return value > kMaxStatusLayers ? kMaxStatusLayers : value;
}

inline std::int16_t& Layers(ActorState& actor, StatusId id) {
    return actor.status[static_cast<std::uint8_t>(id)].layers;
}

inline std::int16_t Layers(const ActorState& actor, StatusId id) {
    return actor.status[static_cast<std::uint8_t>(id)].layers;
}

// 事件满了不静默丢：记 EventOverflow 让调用方看得见（docs/01 §4）。
inline Event* Emit(StepResult& result, EventType type, ActorId source, ActorId target) {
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

inline void EmitPhase(StepResult& result, Phase phase, ActorId source) {
    if (Event* event = Emit(result, EventType::PhaseChanged, source, kNoActor)) {
        event->phase = phase;
    }
}

inline void AddShield(ActorState& actor, ActorId owner, std::int16_t amount, StepResult& result) {
    if (amount == 0) {
        return;
    }
    const std::int16_t before = actor.shield;
    actor.shield = ClampShield(static_cast<std::int16_t>(actor.shield + amount));
    if (Event* event = Emit(result, EventType::ShieldChanged, owner, owner)) {
        event->amount = static_cast<std::int16_t>(actor.shield - before);
    }
}

inline void HealActor(ActorState& actor, ActorId owner, std::int16_t amount, StepResult& result) {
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
inline void DownActor(BattleState& state, ActorId index, StepResult& result) {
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
// source 只管事件归属（表现层飘字挂谁头上）：中毒没有出手人，传 kNoActor；
// 遗物是"谁带的谁触发"，传持有者。
inline void DealRawDamage(BattleState& state, ActorId target, std::int16_t amount,
                          StepResult& result, ActorId source = kNoActor) {
    if (amount <= 0 || !Alive(state, target)) {
        return;
    }
    ActorState& actor = state.actors[target];
    const std::int16_t absorbed = amount < actor.shield ? amount : actor.shield;
    actor.shield = static_cast<std::int16_t>(actor.shield - absorbed);
    const std::int16_t remaining = static_cast<std::int16_t>(amount - absorbed);
    const std::int16_t hpLost = remaining < actor.hp ? remaining : actor.hp;
    actor.hp = static_cast<std::int16_t>(actor.hp - hpLost);
    if (Event* event = Emit(result, EventType::Damage, source, target)) {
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
inline std::uint8_t ExpandTargets(const BattleState& state, ActorId source, TargetKind kind,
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

// 在存活玩家里挑一个当目标（docs/02 §2.8 第四条：选目标只在活着的人里挑）。
// 现在取下标最小的那个；随机版等 Rng 落地后由 EnemyAI 换掉。
inline ActorId PickLivingPlayer(const BattleState& state) {
    for (std::uint8_t i = 0; i < state.playerCount; ++i) {
        const ActorId slot = static_cast<ActorId>(kPlayerActorBase + i);
        if (Alive(state, slot)) {
            return slot;
        }
    }
    return kNoActor;
}

// 敌人选目标：只在存活玩家里摇一个（docs/02 §2.8「只在还活着的玩家中挑」）。
// 只有一个活人时不摇、也不耗随机数；两个以上才消费 Rng，并把 rngState 写回快照
// （docs/01 §9 用点 5：敌人每回合选目标）。顺序一变，同 seed 的结果就变。
inline ActorId PickRandomLivingPlayer(BattleState& state) {
    ActorId living[kMaxPlayers]{};
    std::uint8_t count = 0;
    for (std::uint8_t i = 0; i < state.playerCount; ++i) {
        const ActorId slot = static_cast<ActorId>(kPlayerActorBase + i);
        if (Alive(state, slot)) {
            living[count++] = slot;
        }
    }
    if (count == 0) {
        return kNoActor;
    }
    if (count == 1) {
        return living[0];
    }
    Rng rng{state.rngState};
    const ActorId picked = living[rng.Range(count)];
    state.rngState = rng.state;
    return picked;
}

}  // namespace battle
}  // namespace core
