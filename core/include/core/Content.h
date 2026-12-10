// Content.h —— 内容表（卡牌 / 遗物 / 角色 / 敌人招式）
//
// 契约来源：docs/01_接口约定.md §10
// 规则：加内容 = 加一行数据，不写新函数。
#pragma once

#include "core/Types.h"

namespace core {

// ---------------------------------------------------------------------------
// 效果：一条 EffectDef 作用在一个目标上 = 一次"原子效果"
// ---------------------------------------------------------------------------

enum class EffectVerb : std::uint8_t {
    Damage,       // 伤害：pct > 0 用攻击力倍率，否则用 amount 固定值
    Shield,       // 护盾：同上；防御牌是 pct = 150
    Heal,         // 治疗固定值（修女另有 healBonus）
    Draw,         // 抽牌张数
    Energy,       // 能量增减（可为负）
    Poison,       // 上中毒
    Vulnerable,   // 上脆弱
    Regen,        // 上 Regen
    DamageBonus,  // 只给 Passive 遗物用：第 2 步固定加伤
};

// 目标一律相对施放者（docs/01 §10）。敌人眼里的"敌方"就是玩家位，
// 所以敌招打玩家写 SingleEnemy / AllEnemies，不写 SingleAlly / AllAllies。
enum class TargetKind : std::uint8_t {
    Self,          // 施放者自己
    SingleEnemy,   // 敌对阵营的一个存活角色
    AllEnemies,    // 敌对阵营全体存活角色
    SingleAlly,    // 同阵营的一个存活角色（可以是自己）
    AllAllies,     // 同阵营全体存活角色
};

enum class DamageKind : std::uint8_t {
    None,
    Phys,
    Magic,
};

enum class RelicTiming : std::uint8_t {
    BattleStart,  // 首回合清盾之后，只给持有者
    CardPlayed,   // 每打出一张攻击牌
    TurnEnd,      // 每个玩家各自结算
    Passive,      // 不触发，只在算伤害第 2 步出现
};

// 入局自带 / 宝箱候选池（见 docs/02 §2.7、§2.9）
enum class RelicObtain : std::uint8_t {
    Initial  = 0,  // Adventure::Create 直接写进 RunState.relics
    Treasure = 1,  // 宝箱三选一的候选池
};

struct EffectDef {
    EffectVerb verb   = EffectVerb::Damage;
    TargetKind target = TargetKind::SingleEnemy;
    DamageKind kind   = DamageKind::None;   // 只有 Damage / Shield 用
    std::int16_t amount = 0;                // 固定值 / 层数 / 张数 / 加伤点数
    std::int16_t pct    = 0;                // >0 时忽略 amount，按攻击力 × pct / 100
    StatusId status     = StatusId::Poison; // 只有 Poison / Vulnerable / Regen 用
};

// ---------------------------------------------------------------------------
// 卡牌
// ---------------------------------------------------------------------------

struct CardDef {
    CardId      id   = 0;   // 必须等于在 kCards 里的下标
    std::uint8_t cost = 0;  // 能量
    std::int8_t  lifestealPct = 0;  // 0 = 不吸血；80 = 按 hpLost 的 80% 回血
    EffectDef    effects[kMaxEffectsPerCard]{};
    std::uint8_t effectCount = 0;
    const char*  name = "";  // 只读字面量，不进快照
};

// 有没有 Damage 效果就决定它是不是"攻击牌"，不另设布尔字段（避免两个真相）
constexpr bool IsAttackCard(const CardDef& card) {
    for (std::uint8_t i = 0; i < card.effectCount; ++i) {
        if (card.effects[i].verb == EffectVerb::Damage) {
            return true;
        }
    }
    return false;
}

// ---------------------------------------------------------------------------
// 遗物
// ---------------------------------------------------------------------------

struct RelicDef {
    RelicId      id = 0;
    RelicTiming  timing = RelicTiming::Passive;
    RelicObtain  obtain = RelicObtain::Treasure;  // Initial = 入局自带
    EffectDef    effect{};
    const char*  name = "";
};

// ---------------------------------------------------------------------------
// 角色
// ---------------------------------------------------------------------------

struct CharacterDef {
    std::uint8_t      id = 0;
    std::int16_t      maxHp = 70;
    std::int16_t      atkPhys = 0;
    std::int16_t      atkMagic = 0;
    std::int16_t      bonusPhys = 0;      // 角色自带加伤，进第 2 步
    std::int16_t      bonusMagic = 0;
    std::int16_t      healBonus = 0;      // 修女 +2
    std::int16_t      turnStartShield = 0;  // 守卫 +3
    CardId            pool[kMaxPoolCards]{};
    std::uint8_t      poolCount = 0;
    CardId            starterDeck[kMaxStarterCards]{};
    std::uint8_t      starterCount = 0;
    const char*       name = "";
};

// ---------------------------------------------------------------------------
// 敌人与招式
// ---------------------------------------------------------------------------

struct IntentDef {
    IntentId     id = 0;
    // 相对施放者：敌招打玩家用 SingleEnemy / AllEnemies，别用 SingleAlly / AllAllies
    TargetKind   target = TargetKind::SingleEnemy;
    EffectDef    effects[kMaxEffectsPerIntent]{};
    std::uint8_t effectCount = 0;
    const char*  name = "";
};

struct EnemyDef {
    std::uint16_t id = 0;
    std::int16_t  maxHp = 1;
    IntentId      intents[kMaxIntentsPerEnemy]{};
    std::uint8_t  intentCount = 0;       // 第一阶段序列长度，有效区间 [0, intentCount)
    std::int16_t  phaseHpPct = 0;        // 血量低于 maxHp 的百分之几切第二阶段；0 = 不切
    std::uint8_t  phaseIntentFrom = 0;   // 第二阶段起点，有第二阶段时必须 == intentCount
    std::uint8_t  phaseIntentCount = 0;  // 第二阶段长度；0 = 没有第二阶段，
                                         // 有效区间 [phaseIntentFrom, phaseIntentFrom + phaseIntentCount)
    const char*   name = "";
};

// ---------------------------------------------------------------------------
// 表本体（定义在 core/src/Content.cpp）
//
// 声明成"外部长度未知的数组"而不是 constexpr 数组，原因：
// 表放在 .cpp 里，static_assert 才能写在定义旁边、检查真实长度。
// ---------------------------------------------------------------------------

extern const CardDef    kCards[];
extern const RelicDef   kRelics[];
extern const CharacterDef kCharacters[];
extern const IntentDef  kIntents[];
extern const EnemyDef   kEnemies[];

extern const std::uint16_t kCardCount;
extern const std::uint16_t kRelicCount;
extern const std::uint8_t  kCharacterCount;
extern const std::uint16_t kIntentCount;
extern const std::uint16_t kEnemyCount;

// 启动/测试时调用：检查 ID 连续、count 不越界、所有引用都在有效范围内。
// 返回 nullptr 表示通过；否则返回静态字符串，说明第一处错误。
const char* ValidateContent();

}  // namespace core
