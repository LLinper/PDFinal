// EnemyAI.cpp —— 敌人意图（A 写）
//
// 规则来源：docs/02 §2.8（意图提前一回合可见、固定序列出招、按 phaseHpPct 切第二阶段、
// 目标只在存活玩家里挑）。
//
// 目标选择用 `battle::PickRandomLivingPlayer`：`Rng` 已由 DeckOps.cpp 落地（12-12），
// 随机数消费顺序按 docs/01 §9 用点 4、5 走，A5 对消耗顺序时要盯这条路径。
#include "BattleModules.h"

#include <cstdint>

#include "BattleShared.h"

namespace core {

using namespace battle;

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
    actor.intentTarget = PickRandomLivingPlayer(state);

    ++actor.enemyScriptIndex;
    if (actor.enemyScriptIndex >= static_cast<std::uint16_t>(begin + count)) {
        actor.enemyScriptIndex = begin;
    }

    if (Event* event = Emit(result, EventType::IntentChanged, enemy, actor.intentTarget)) {
        event->amount = static_cast<std::int16_t>(actor.intent);
    }
}

}  // namespace core
