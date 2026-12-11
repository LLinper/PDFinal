// BattleModules.h —— 战斗五个内部模块的入口（A 维护，B 按此实现自己那两个）
//
// 契约来源：docs/01 §3 / §5、docs/02 §2.2、preDiscuss/33 §4
//
// 分层：这个头只给 core 内部用，core/include/core/*.h 里不出现这里的任何类型。
//       tests / game / net 都看不到它。
//
// 分工：
//   DeckOps、DamageResolver          —— B 写；纯函数，只读状态、只改传进来的
//                                       ActorState，绝不往 StepResult 里写事件。
//   TurnEngine、EffectResolver、EnemyAI —— A 写；事件只由这三个模块产生。
//
// 三条约定（33 §4）：
//   1. 伤害只有一个入口 DamageResolver::Compute，Step 与三个预览都调它，
//      否则必然出现"显示 8、实际打 7"。
//   2. 护盾 / 治疗 / 能量 / 抽牌不是伤害，归 EffectResolver，别写进 DamageResolver。
//   3. Rng 的 state 存在 BattleState.rngState 里，洗牌与抽牌都从外面传 Rng&。
#pragma once

#include <cstdint>

#include "core/Core.h"

#include "Rng.h"  // 同目录的声明；xorshift32 的实现放 DeckOps.cpp 末尾（B 写）

namespace core {

// ---------------------------------------------------------------------------
// 伤害：八步里第 1～7 步的中间量，Step 与三个预览共用同一份计算
// ---------------------------------------------------------------------------

struct DamageResult {
    bool valid = false;  // false：这条效果不是伤害（effect.verb != Damage）

    std::int16_t base = 0;            // 第 1 步：atk × pct / 100；pct == 0 时取 amount
    std::int16_t bonus = 0;           // 第 2 步：Passive 遗物固定点 + 角色加成
    std::int16_t amount = 0;          // 第 3～5 步之后、护盾之前的最终伤害（≥ 0）
    std::int16_t shieldAbsorbed = 0;  // 第 6 步：被目标护盾吃掉的部分
    std::int16_t hpLost = 0;          // 第 7 步：真正扣掉的血
    bool lethal = false;              // 第 7 步之后：hpLost ≥ 目标当前血量

    // 第 4 步脆弱带来的增量。事件里的 amountAmp 就用它，保证
    // amountBase + amountBonus + amountAmp == amount 这条恒等式只有一个算法。
    std::int16_t amp() const { return static_cast<std::int16_t>(amount - base - bonus); }
};

// ---------------------------------------------------------------------------
// B：伤害八步
// ---------------------------------------------------------------------------

class DamageResolver {
public:
    // 纯函数，不写事件、不改任何入参。
    //
    // 逐条对齐 docs/02 §2.2：
    //   第 1 步  base    = effect.pct > 0 ? atk(按 effect.kind) × pct / 100 : effect.amount
    //   第 2 步  bonus   = Passive 遗物 DamageBonus + 角色 bonusPhys/bonusMagic
    //   （敌人不是玩家：attacker.kind == Enemy 时第 1 步就是 effect.amount，第 2 步恒为 0）
    //   第 3 步  base + bonus
    //   第 4 步  目标有 Vulnerable → ×(100 + kStatusVulnerableAmpPct) / 100，向下取整
    //   第 5 步  不足 0 取 0
    //   第 6 步  shieldAbsorbed = min(目标护盾, amount)
    //   第 7 步  hpLost = min(amount - shieldAbsorbed, 目标 hp)
    //   第 8 步  吸血不在这里（要 CardDef.lifestealPct，归 EffectResolver）
    //
    // effect.verb != Damage 时返回 valid = false 的默认值。
    static DamageResult Compute(const ActorState& attacker, const ActorState& target,
                                const EffectDef& effect);
};

// ---------------------------------------------------------------------------
// B：牌堆
// ---------------------------------------------------------------------------

class DeckOps {
public:
    // Fisher–Yates，只动 [0, drawCount) 这一段，其它字段不碰。
    static void ShuffleDraw(ActorState&, Rng&);

    // 抽 want 张：
    //   - 手牌到 kMaxHand 就停，多出来的留在抽牌堆（不丢）；
    //   - 抽牌堆空了先 DiscardHand 式的洗回（弃牌堆 → 抽牌堆）；
    //   - 返回实际抽到的张数，抽到的牌在 hand[旧 handCount, 旧 handCount + N) 里，
    //     World 按这个区间逐张发 CardMoved 事件。
    static std::uint8_t Draw(ActorState&, Rng&, std::uint8_t want);

    // 手牌 hand[handIndex] → 弃牌堆，后面的牌前移一位。
    static void DiscardCard(ActorState&, std::uint8_t handIndex);

    // 整个手牌进弃牌堆，handCount 归 0。
    static void DiscardHand(ActorState&);
};

// ---------------------------------------------------------------------------
// A：回合五阶段
// ---------------------------------------------------------------------------

class TurnEngine {
public:
    // 从当前阶段往下推，直到停在"能接命令"的阶段（PlayerAction）或战斗结束。
    // 一次 Step 可能连跨多个阶段；阶段边界发 PhaseChanged。
    // 每个"玩家各自结束"的结算（中毒、Regen、回合结束遗物）都在这里做。
    static void Advance(BattleState&, StepResult&);

    // ③ 只结算点结束的这一个人：中毒 → 脆弱 −1 → Regen →「回合结束」遗物
    //    → 弃掉手牌 → 标记已结束，然后把 phase 置为 PlayerEnd 交给 Advance。
    // 与 Advance 分开是因为"谁点的结束"只有 Step 知道。
    static void EndPlayerTurn(BattleState&, ActorId player, StepResult&);

    // 死亡与终局判定（docs/01 §3.4）：存活玩家为 0 → Defeat；敌人为 0 → Victory；
    // 同时成立按 Defeat。返回 true = 战斗已经结束，调用方必须立即停。
    // 每个原子效果结算完都要调一次。
    static bool SettleOutcome(BattleState&, StepResult&);
};

// ---------------------------------------------------------------------------
// A：一条 EffectDef × 一个目标 = 一次原子效果
// ---------------------------------------------------------------------------

class EffectResolver {
public:
    // 结算完立刻判终局（docs/01 §3.4）：判出结果就标 outcome，调用方负责"立即停"。
    // 目标在结算前已倒下：跳过，不报错、不发事件。
    // lifestealPct 来自 CardDef（0 = 不吸血），第 8 步按 hpLost 结算，属于同一次原子效果。
    static void Apply(BattleState&, ActorId source, ActorId target, const EffectDef&,
                      StepResult&, std::int8_t lifestealPct = 0);

    // 支援预览（治疗 / 护盾 / 能量 / 抽牌），与 Apply 共用同一段计算。
    // target 与 beneficiary 不是一回事：盾击的 target 是敌人、beneficiary 是自己。
    static SupportPreview PreviewSupport(const BattleState&, ActorId caster, const CardDef&,
                                         ActorId target, ActorId beneficiary);
};

// ---------------------------------------------------------------------------
// A：敌人意图
// ---------------------------------------------------------------------------

class EnemyAI {
public:
    // 选下一招、选目标、按 phaseHpPct 切第二阶段，然后发 IntentChanged。
    // 只用 state.rngState（Rng），不许另开随机源。
    static void UpdateIntent(BattleState&, ActorId enemy, StepResult&);
};

}  // namespace core
