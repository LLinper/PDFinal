// Types.h —— 全项目共用的基本类型、容量上限、枚举
//
// 契约来源：docs/01_接口约定.md §2、§3.1、§4
// 这个头文件只放"到处都要用"的东西，不放结构体和类。
#pragma once

#include <cstddef>
#include <cstdint>

namespace core {

// ---------------------------------------------------------------------------
// 句柄类型：一律用下标，不用指针（指针进不了快照）
// ---------------------------------------------------------------------------

using ActorId  = std::uint8_t;   // 0–3 玩家位，4–11 敌人位
using CardId   = std::uint16_t;  // 有效范围 [0, kCardCount)
using RelicId  = std::uint16_t;  // 有效范围 [0, kRelicCount)
using IntentId = std::uint16_t;  // 有效范围 [0, kIntentCount)

inline constexpr ActorId kNoActor = 0xFF;  // "没有目标"
inline constexpr std::uint8_t kNoNode = 0xFF;  // "还没进节点"

// 玩家位和敌人位在下标空间里是分开的两段
inline constexpr std::uint8_t kPlayerActorBase = 0;
inline constexpr std::uint8_t kEnemyActorBase  = 4;

// ---------------------------------------------------------------------------
// 容量上限
//
// 全部 constexpr：数组按容量开，但只有 [0, count) 是合法内容。
// "编号在容量内、内容不存在"必须被拒绝，不许读越界的空槽。
// ---------------------------------------------------------------------------

inline constexpr std::uint8_t  kMaxPlayers          = 4;    // 现在只用 1～2
inline constexpr std::uint8_t  kMaxEnemies          = 8;
inline constexpr std::uint8_t  kMaxActors           = 12;   // 玩家位 + 敌人位
inline constexpr std::uint8_t  kMaxHand             = 10;
inline constexpr std::uint16_t kMaxDeck             = 40;
inline constexpr std::uint8_t  kMaxRelics           = 4;    // 每人
inline constexpr std::uint8_t  kStatusCount         = 3;    // 中毒 / 脆弱 / Regen
inline constexpr std::uint8_t  kMaxEffectsPerCard   = 4;
inline constexpr std::uint8_t  kMaxEffectsPerIntent = 3;
inline constexpr std::uint8_t  kMaxIntentsPerEnemy  = 8;
inline constexpr std::uint16_t kMaxEventsPerStep    = 256;
inline constexpr std::uint16_t kMaxCardDefs         = 96;
inline constexpr std::uint16_t kMaxRelicDefs        = 32;
inline constexpr std::uint16_t kMaxIntentDefs       = 128;
inline constexpr std::uint8_t  kMaxCharacterDefs    = 4;
inline constexpr std::uint16_t kMaxEnemyDefs        = 32;   // 敌人表容量（不是 kMaxEnemies：那是场上敌人位）
inline constexpr std::uint8_t  kMaxMapNodes         = 16;
inline constexpr std::uint8_t  kMaxChapterEntries   = 4;   // 一章的入口节点上限
inline constexpr std::uint8_t  kMaxEncounterEnemies = 3;   // 本轮遭遇最多同场敌人（World 仍支持 kMaxEnemies=8）
inline constexpr std::uint8_t  kMaxRewardChoices    = 3;
inline constexpr std::uint8_t  kMaxPoolCards        = 16;   // 每个角色卡池（v0.2 为本章新卡牌留位）
inline constexpr std::uint8_t  kMaxStarterCards     = 10;   // 初始牌组

// 数值上限：字段是 int16_t，不设上限迟早溢出；写入前一律 clamp
inline constexpr std::int16_t kMaxShield        = 999;
inline constexpr std::int16_t kMaxStatusLayers  = 999;
inline constexpr std::int16_t kMaxEnergy        = 5;   // 能量上限（docs/02 §2.5：蓄能卡顶到 5 就截断）
inline constexpr std::int16_t kMaxHp            = 32767;

// 快照版本：BattleState / RunState 加字段就 +1，Load 拒绝不匹配的版本
// v4→v5：ChapterDef / EncounterDef + RunState.chapterId + 群敌/营火。
inline constexpr std::uint32_t kSnapshotVersion = 5;

// ---------------------------------------------------------------------------
// 状态与阵营
// ---------------------------------------------------------------------------

enum class ActorKind : std::uint8_t {
    Player,
    Enemy,
};

// 护盾不是状态，是 ActorState 的字段
enum class StatusId : std::uint8_t {
    Poison      = 0,  // 回合结束每层掉 2 点，可被护盾挡住
    Vulnerable  = 1,  // 受到的攻击伤害 +50%
    Regen       = 2,  // 血量 < 50% 时消耗 1 层回 3 点
};

enum class Outcome : std::uint8_t {
    Ongoing,
    Victory,
    Defeat,
};

enum class RunOutcome : std::uint8_t {
    Ongoing,
    Victory,
    Defeat,
};

// ---------------------------------------------------------------------------
// 回合阶段
//
// PlayerEnd 是针对"某一个人"的瞬时阶段：点了结束就进、结算完就回 PlayerAction。
// 详见 docs/01 §3.3。
// ---------------------------------------------------------------------------

enum class Phase : std::uint8_t {
    PlayerStart,
    PlayerAction,
    PlayerEnd,
    EnemyTurn,
    BattleOver,
};

// ---------------------------------------------------------------------------
// 命令：只描述意图，不含任何结果
// ---------------------------------------------------------------------------

enum class Verb : std::uint8_t {
    PlayCard,  // 出第 handIndex 张牌，目标 target
    EndTurn,   // 该玩家结束本回合
};

// 规则层的错误码。StaleRequest 只由 net 层产生，规则层永不返回。
enum class StepCode : std::uint8_t {
    Ok = 0,
    IllegalPhase,
    NotYourTurn,
    InvalidActor,
    HandIndexOutOfRange,
    NotEnoughEnergy,
    TargetInvalid,
    ContentError,
    BattleOver,
    EventOverflow,
    StaleRequest,
    InternalError,
};

// 冒险层的错误码
enum class RunCode : std::uint8_t {
    Ok = 0,
    NotPending,
    IndexOutOfRange,
    NodeNotReachable,
    RunOver,
    InternalError,
};

}  // namespace core
