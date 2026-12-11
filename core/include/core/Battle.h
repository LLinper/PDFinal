// Battle.h —— 战斗状态、命令、事件、快照、World 入口
//
// 契约来源：docs/01_接口约定.md §3、§4、§5、§6、§7
// 这里是"整包"：全是 POD，不放指针、不放 STL、不放浮点。
#pragma once

#include <type_traits>

#include "core/Types.h"

namespace core {

// ---------------------------------------------------------------------------
// 角色状态：每个玩家、每个敌人各一份，只装数，不算数
// ---------------------------------------------------------------------------

struct StatusStack {
    StatusId     id = StatusId::Poison;
    std::int16_t layers = 0;  // 0 表示没有这个状态
};

struct ActorState {
    ActorKind kind = ActorKind::Player;

    // 身份
    std::uint8_t characterId = 0;  // 玩家：0 战士 / 1 法师 / 2 修女 / 3 守卫
    std::uint16_t enemyId = 0;     // 敌人：指向 kEnemies
    std::uint16_t enemyScriptIndex = 0;  // 敌人：固定序列出到第几招
    bool enemyPhaseTwo = false;          // 敌人：是否已切到第二阶段招式

    // 数值（atkPhys / atkMagic 不含遗物与角色加成，派生值不入库）
    std::int16_t hp = 0;
    std::int16_t maxHp = 0;
    std::int16_t shield = 0;
    std::int16_t atkPhys = 0;
    std::int16_t atkMagic = 0;
    std::int16_t energy = 0;

    // 状态
    StatusStack status[kStatusCount]{};

    // 牌
    CardId       hand[kMaxHand]{};
    std::uint8_t handCount = 0;
    CardId       draw[kMaxDeck]{};
    std::uint16_t drawCount = 0;     // 有效区间 [0, drawCount)
    CardId       discard[kMaxDeck]{};
    std::uint16_t discardCount = 0;

    // 遗物（个人一套，不共享）
    RelicId      relics[kMaxRelics]{};
    std::uint8_t relicCount = 0;

    // 敌人意图
    IntentId intent = 0;
    ActorId  intentTarget = kNoActor;

    // 本回合是否已结束（倒下时置 true，不再阻塞敌人回合）
    bool hasEndedTurn = false;
};

struct BattleState {
    ActorState actors[kMaxActors]{};
    std::uint8_t actorCount = 0;   // 玩家数 + 敌人数
    std::uint8_t playerCount = 0;  // 1 或 2（3～4 预留）
    std::uint8_t enemyCount = 0;

    Phase   phase = Phase::PlayerStart;
    bool    battleStartApplied = false;  // 「战斗开始」遗物只触发一次
    Outcome outcome = Outcome::Ongoing;
    std::uint16_t round = 0;

    std::uint32_t rngState = 0;  // 唯一随机源，随快照走
};

// ---------------------------------------------------------------------------
// 命令与结果
// ---------------------------------------------------------------------------

struct Command {
    Verb         verb = Verb::PlayCard;
    ActorId      actor = kNoActor;
    std::uint8_t handIndex = 0;
    ActorId      target = kNoActor;

    // 发这条命令时看到的回合号（`World::State().round`），由调用方填。
    // core 发现它与当前 round 不符就回 `StaleRequest`、不结算——这是"连点结束回合
    // 在下一回合生效"的防线（docs/01 §4、§13.3）：同一回合内第二次靠
    // `hasEndedTurn` 挡，跨轮只能靠这个字段。
    // 0 = 不校验，只给单机表现层与用例用；联机与存档回放必须填真实回合号。
    std::uint16_t round = 0;
};

// ---------------------------------------------------------------------------
// 事件：core → 表现层。定长、可拷贝、不含字符串
// ---------------------------------------------------------------------------

enum class EventType : std::uint8_t {
    Damage,
    StatusApplied,
    ShieldChanged,
    ShieldCleared,
    Heal,
    CardMoved,
    EnergyChanged,
    IntentChanged,
    PhaseChanged,
    ActorDowned,
};

struct Event {
    EventType type = EventType::Damage;
    ActorId   source = kNoActor;
    ActorId   target = kNoActor;

    // Damage：amount = base + bonus + amp = shieldAbsorbed + hpLost
    std::int16_t amount = 0;
    std::int16_t amountBase = 0;
    std::int16_t amountBonus = 0;
    std::int16_t amountAmp = 0;
    std::int16_t shieldAbsorbed = 0;
    std::int16_t hpLost = 0;

    StatusId status = StatusId::Poison;
    CardId   card = 0;
    Phase    phase = Phase::PlayerStart;
    std::uint8_t index = 0;
    bool movedToDiscard = false;
};

struct StepResult {
    StepCode code = StepCode::Ok;
    std::uint16_t eventCount = 0;
    Event events[kMaxEventsPerStep]{};
};

// ---------------------------------------------------------------------------
// 预览：卡面与"实际能打多少"分开，字段各有归属
// ---------------------------------------------------------------------------

struct CardFace {
    std::int16_t base = 0;   // 卡面主数字：6
    std::int16_t bonus = 0;  // 卡面括号：+2
};

struct DamagePreview {
    bool valid = false;  // false = 这个组合没有可预览的伤害
    std::int16_t total = 0;
    std::int16_t shieldAbsorbed = 0;
    std::int16_t hpLost = 0;
    bool lethal = false;
};

// 支援预览：治疗 / 护盾 / 能量 / 抽牌。target 与 beneficiary 不是一回事，
// 见 World::PreviewSupport 的注释。
struct SupportPreview {
    bool          valid = false;   // false = 此刻没有会生效的支援效果
    std::int16_t  heal = 0;        // 已含修女 healBonus
    std::int16_t  shield = 0;      // 已含上限截断
    std::int16_t  energy = 0;      // 可负
    std::uint8_t  draw = 0;        // 实际抽几张
};

// ---------------------------------------------------------------------------
// 快照
// ---------------------------------------------------------------------------

struct Snapshot {
    std::uint32_t version = kSnapshotVersion;
    std::uint32_t checksum = 0;  // FNV-1a 32，覆盖 state 的字节
    BattleState   state{};
};

static_assert(std::is_trivially_copyable_v<Snapshot>, "Snapshot 必须能整块拷贝");
static_assert(std::is_trivially_copyable_v<BattleState>, "BattleState 必须能整块拷贝");

// 快照校验和：FNV-1a 32，按固定顺序折叠**有效字段**（docs/01 §7）。
//
// 不用 `memcpy` 出来的原始字节：`BattleState` 里有填充字节（`ActorState` 的
// `bool` 之后、`StatusStack` 的 `StatusId` 之后），填充字节的值不保证被初始化；
// 联机又是逐字段解码的（§14），两端填充字节本来就可能不同，按字节算会让
// "内容一模一样"的快照校验失败。这里只折叠 [0, count) 的有效内容，
// 手牌 / 牌堆 / 遗物的槽外残留也不参与——它们不承载状态。
//
// 用例造局面（tests/TestHelpers.h）与联机校验都必须调这一个函数，别各写一份。
std::uint32_t SnapshotChecksum(const BattleState& state);

// ---------------------------------------------------------------------------
// 建局配置
// ---------------------------------------------------------------------------

struct PlayerSetup {
    std::uint8_t characterId = 0;
    // 起始血量：0 = 用角色表的 maxHp（联机开战即满血）；必须在 (0, maxHp] 内
    std::int16_t hp = 0;
    CardId       deck[kMaxDeck]{};
    std::uint16_t deckCount = 0;
    RelicId      relics[kMaxRelics]{};
    std::uint8_t relicCount = 0;
};

struct BattleConfig {
    std::uint8_t playerCount = 1;  // 1（单机）或 2（局域网）
    PlayerSetup  players[kMaxPlayers]{};
    std::uint8_t enemyCount = 0;
    std::uint16_t enemyIds[kMaxEnemies]{};
};

// ---------------------------------------------------------------------------
// World —— 战斗入口
//
// 写状态只有三个地方：Create（建局）、Step（战斗）、Load（恢复）。
// 其它公开方法全部 const，只读。
// ---------------------------------------------------------------------------

class World {
public:
    World() = default;

    // 建局；配置引用了不存在的内容时 IsValid() 为 false
    static World Create(const BattleConfig& cfg, std::uint32_t seed);
    bool IsValid() const;

    // 唯一的战斗入口。被拒绝时状态逐字节不变。
    StepResult Step(const Command& cmd);

    // 卡面：只算第 1、2 步（含遗物与角色加成），不含目标状态
    CardFace CardFaceDamage(ActorId attacker, CardId card) const;

    // 预览：对指定目标算第 4～7 步的结果；valid = false 表示没有可预览的伤害
    DamagePreview PreviewDamage(ActorId attacker, CardId card, ActorId target) const;

    // 支援预览：target = 出牌时玩家选的目标（command.target，Self / All* 牌传 kNoActor）；
    // beneficiary = 要预览的受益者，必须是 caster 的己方存活角色。
    // 盾击这类牌两者不同：target 是敌人，beneficiary 是自己。
    SupportPreview PreviewSupport(ActorId caster, CardId card, ActorId target,
                                  ActorId beneficiary) const;

    const BattleState& State() const;

    Snapshot Save() const;
    bool     Load(const Snapshot& s);  // 校验不过返回 false，且不改原状态

private:
    // 实现待填：BattleState + 五个内部模块（DeckOps / DamageResolver /
    // TurnEngine / EnemyAI / EffectResolver），见 core/README.md
    BattleState state_{};
    bool        valid_ = false;
};

}  // namespace core
