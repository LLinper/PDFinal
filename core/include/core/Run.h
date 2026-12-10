// Run.h —— 单机冒险：地图、三选一、跨战斗继承
//
// 契约来源：docs/01_接口约定.md §6.3、§7
// 联机不建 Adventure（只打一场），见 docs/02 §2.9。
#pragma once

#include <type_traits>

#include "core/Battle.h"
#include "core/Types.h"

namespace core {

// 节点类型
enum class NodeKind : std::uint8_t {
    Battle   = 0,  // 普通战斗
    Boss     = 1,  // 首领战
    Treasure = 2,  // 宝箱：不打架，进节点直接三选一遗物
};

// 奖励种类：战后选牌 / 宝箱选遗物（docs/01 §6.3）
enum class RewardKind : std::uint8_t {
    Card  = 0,
    Relic = 1,
};

struct MapNode {
    std::uint8_t kind = 0;      // NodeKind
    std::uint8_t layer = 0;     // 0～2
    std::uint8_t next[2]{kNoNode, kNoNode};  // 后继节点下标，kNoNode 表示没有
    std::uint8_t nextCount = 0;
    bool         cleared = false;
};

struct RewardChoice {
    RewardKind   kind = RewardKind::Card;  // Card = 战后选牌；Relic = 宝箱选遗物
    CardId       cards[kMaxRewardChoices]{};
    RelicId      relics[kMaxRewardChoices]{};
    std::uint8_t count = 0;    // 候选个数，1～3
    bool         pending = false;  // true = 正在等玩家选一个
};

struct RunStats {
    std::uint16_t battlesWon = 0;
    std::uint16_t roundsPlayed = 0;
    std::int32_t  damageDealt = 0;
};

struct RunState {
    std::uint8_t characterId = 0;

    // 跨战斗继承：血量（不自动回血）、牌组、遗物、统计
    std::int16_t hp = 0;
    std::int16_t maxHp = 0;
    CardId       deck[kMaxDeck]{};
    std::uint16_t deckCount = 0;
    RelicId      relics[kMaxRelics]{};
    std::uint8_t relicCount = 0;

    MapNode      nodes[kMaxMapNodes]{};
    std::uint8_t nodeCount = 0;
    std::uint8_t currentNode = kNoNode;  // kNoNode = 还没进节点
    RewardChoice reward;
    RunStats     stats;
    RunOutcome   outcome = RunOutcome::Ongoing;
    std::uint32_t rngState = 0;
};

struct RunResult {
    RunCode code = RunCode::Ok;  // 冒险不产出事件流：界面 diff RunState 即可
};

struct RunSnapshot {
    std::uint32_t version = kSnapshotVersion;
    std::uint32_t checksum = 0;
    RunState      state{};
};

static_assert(std::is_trivially_copyable_v<RunState>, "RunState 必须能整块拷贝");
static_assert(std::is_trivially_copyable_v<RunSnapshot>, "RunSnapshot 必须能整块拷贝");

// ---------------------------------------------------------------------------
// Adventure —— 单机一章的入口
//
// 只回写四个字段：hp / deck / relics / stats。别的字段不许动。
// ---------------------------------------------------------------------------

class Adventure {
public:
    Adventure() = default;

    static Adventure Create(std::uint8_t characterId, std::uint32_t seed);
    bool IsValid() const;

    // 只能进当前可达节点；还在等三选一时返回 NotPending
    RunResult EnterNode(std::uint8_t nodeIndex);

    // 用当前节点和冒险状态生成这一场的 BattleConfig
    BattleConfig MakeBattleConfig() const;

    // 战斗结束后回写约定字段（hp / deck / relics / stats）
    RunResult ApplyBattleResult(const BattleState& final);

    // 三选一：index 必须在 [0, reward.count) 内
    RunResult ChooseReward(std::uint8_t index);

    const RunState& State() const;

    RunSnapshot Save() const;
    bool        Load(const RunSnapshot& s);  // 校验不过返回 false，且不改原状态

private:
    RunState state_{};
    bool     valid_ = false;
};

}  // namespace core
