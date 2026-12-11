// EnemyAI.cpp —— 敌人意图（A 写）
//
// 规则来源：docs/02 §2.8（意图提前一回合可见、固定序列出招、按 phaseHpPct 切第二阶段）。
//
// 还没接的一处：随机选目标要 `Rng::Next` / `Rng::Range`，而这两个函数的实现按约定
// 放在 DeckOps.cpp 里、目前还没写，谁引用谁 LNK2019。所以现在先取"下标最小的存活
// 玩家"，等 Rng 落地再换成随机（顺便对齐 docs/01 §9 的随机消耗顺序）。
#include "BattleModules.h"

#include <cstdint>

#include "BattleShared.h"

namespace core {

using namespace battle;

namespace {

ActorId PickTarget(const BattleState& state) {
    // TODO: 这里要随机挑一个存活玩家。Rng::Next / Rng::Range 只有声明，
    //       实现按约定在 DeckOps.cpp、还没落地，引用会 LNK2019；
    //       先取下标最小的存活玩家，等 Rng 落地换成随机（对齐 docs/01 §9）。
    for (std::uint8_t i = 0; i < state.playerCount; ++i) {
        const ActorId slot = static_cast<ActorId>(kPlayerActorBase + i);
        if (Alive(state, slot)) {
            return slot;
        }
    }
    return kNoActor;  // 没有存活玩家：这一招打不出去
}

}  // namespace

void EnemyAI::UpdateIntent(BattleState& state, ActorId enemy, StepResult& result) {
    ActorState& actor = state.actors[enemy];
    if (actor.kind != ActorKind::Enemy || actor.enemyId >= kEnemyCount) {
        return;
    }
    const EnemyDef& def = kEnemies[actor.enemyId];

    // 第二阶段：血量低于 maxHp 的 phaseHpPct% 时换到第二段招式，只切一次
    if (!actor.enemyPhaseTwo && def.phaseHpPct > 0 && def.phaseIntentCount > 0 &&
        static_cast<std::int32_t>(actor.hp) * 100 <
            static_cast<std::int32_t>(def.maxHp) * def.phaseHpPct) {
        actor.enemyPhaseTwo = true;
        actor.enemyScriptIndex = def.phaseIntentFrom;
    }

    // 固定序列出招：走完一轮回到序列起点
    const std::uint8_t begin = actor.enemyPhaseTwo ? def.phaseIntentFrom : 0;
    const std::uint8_t count = actor.enemyPhaseTwo ? def.phaseIntentCount : def.intentCount;
    if (count == 0) {
        actor.intentTarget = kNoActor;
        return;
    }

    if (actor.enemyScriptIndex < begin ||
        actor.enemyScriptIndex >= static_cast<std::uint16_t>(begin + count)) {
        actor.enemyScriptIndex = begin;
    }
    // intents[] 里两段是连着的：第一阶段 [0, intentCount)，第二阶段紧接在后面，
    // 所以 enemyScriptIndex 本身就是 intents 的下标（phaseIntentFrom == intentCount）。
    const IntentId intent = def.intents[actor.enemyScriptIndex];
    if (intent >= kIntentCount) {
        actor.intentTarget = kNoActor;
        return;
    }

    actor.intent = intent;
    actor.intentTarget = PickTarget(state);

    ++actor.enemyScriptIndex;
    if (actor.enemyScriptIndex >= static_cast<std::uint16_t>(begin + count)) {
        actor.enemyScriptIndex = begin;
    }

    if (Event* event = Emit(result, EventType::IntentChanged, enemy, actor.intentTarget)) {
        event->amount = static_cast<std::int16_t>(actor.intent);
    }
}

}  // namespace core
