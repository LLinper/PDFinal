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
    Rest     = 3,  // 营火：不打架，进节点回复 maxHp/7，节点随即完成
};

// 奖励种类：战后选牌 / 宝箱选遗物（docs/01 §6.3）
enum class RewardKind : std::uint8_t {
    Card  = 0,
    Relic = 1,
};

struct RewardChoice {
    RewardKind   kind = RewardKind::Card;  // Card = 战后选牌；Relic = 宝箱选遗物
    CardId       cards[kMaxRewardChoices]{};
    RelicId      relics[kMaxRewardChoices]{};
    std::uint8_t count = 0;    // 待选时固定 3；非待选为 0
    bool         pending = false;  // true = 正在等玩家选一个
};

// 公开奖励生成结果（单机 Adventure 与联机主机共用）。
// code != Ok 时 choice/count 全空、nextRng 原样返回，调用方不得发布半份奖励。
struct RewardDraw {
    RunCode      code = RunCode::Ok;
    RewardChoice choice{};
    std::uint32_t nextRng = 0;
};

// 按玩家顺序 0..playerCount-1 连续生成；任一失败则整批失败，不暴露前面的部分结果。
struct TeamRewardDraw {
    RunCode      code = RunCode::Ok;
    RewardChoice offers[kMaxPlayers]{};
    std::uint32_t nextRng = 0;
};

// 一场遭遇的敌人配置。群敌人的每个成员可以重复（例如两个同种虚弱敌人）。
struct EncounterDef {
    std::uint8_t  enemyCount = 0;  // 有效值 1～kMaxEncounterEnemies
    std::uint16_t enemyIds[kMaxEncounterEnemies]{};
};

struct MapNode {
    std::uint8_t kind = 0;      // NodeKind
    std::uint8_t layer = 0;     // 仅表现层用；v0.2 的图最大到 8
    std::uint8_t next[2]{kNoNode, kNoNode};  // 后继节点下标，kNoNode 表示没有
    std::uint8_t nextCount = 0;
    EncounterDef encounter{};   // 当前遭遇；非战斗节点为空
    bool         cleared = false;
};

// 章节定义的节点。只读模板；运行中的 cleared 不放在这里。
struct NodeDef {
    std::uint8_t kind = 0;      // NodeKind
    std::uint8_t layer = 0;     // 仅表现层用
    std::uint8_t next[2]{kNoNode, kNoNode};
    std::uint8_t nextCount = 0;
    EncounterDef encounter{};
};

// 一章的只读蓝图。地图数据由 A 写（定义在 core/src/Adventure.cpp）。
struct ChapterDef {
    std::uint8_t  id = 0;
    const char*   name = "";
    std::uint8_t  nodeCount = 0;
    std::uint8_t  entryCount = 0;
    std::uint8_t  entries[kMaxChapterEntries]{};
    NodeDef        nodes[kMaxMapNodes]{};
};

struct RunStats {
    std::uint16_t battlesWon = 0;
    std::uint16_t roundsPlayed = 0;
};

struct RunState {
    std::uint8_t characterId = 0;
    std::uint8_t chapterId = 0;  // 本轮 v0.2 只有一章：0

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

// 营火回复 / 团队胜利后倒下返场共用的 1/7 规则：
// max(1, floor(maxHp / 7))，maxHp<=0 时返回 0。当前角色 maxHp=70 → 10。
inline std::int16_t OneSeventhRecovery(const std::int16_t maxHp) {
    if (maxHp <= 0) return 0;
    const std::int16_t seventh = static_cast<std::int16_t>(maxHp / 7);
    return seventh > 0 ? seventh : 1;
}

// 章节蓝图（定义在 core/src/Adventure.cpp）。ValidateChapter 返回 nullptr 表示合法，
// 否则返回静态错误说明；它只查蓝图本身，不依赖某个存档里的进度。
extern const ChapterDef kChapters[];
extern const std::uint8_t kChapterCount;
const char* ValidateChapter(const ChapterDef& chapter);

// ---------------------------------------------------------------------------
// 奖励候选生成器（A 的 core）：单机 Adventure 和联机主机必须共用这一份。
//
// DrawCardReward：牌组已满 kMaxDeck 时自动跳过，返回 Ok + pending=false/count=0，
//                 且 nextRng == 入参 rngState（不消耗随机数）。
// DrawRelicReward：候选不足 3 个或遗物槽已满为 InternalError，不生成残缺候选。
// DrawTeamRewards：按 players[0]、players[1]… 的顺序逐个生成；顺序消耗同一个 RNG。
// ---------------------------------------------------------------------------
RewardDraw DrawCardReward(const PlayerSetup& player, std::uint32_t rngState);
RewardDraw DrawRelicReward(const PlayerSetup& player, std::uint32_t rngState);
TeamRewardDraw DrawTeamRewards(RewardKind kind,
                               const PlayerSetup* players,
                               std::uint8_t playerCount,
                               std::uint32_t rngState);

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

    // 正式跳过当前待选的卡牌/遗物：不改牌组、遗物和随机数，只清除待选态。
    // 没有待选奖励返回 NotPending，冒险已结束返回 RunOver。
    RunResult SkipReward();

    const RunState& State() const;

    RunSnapshot Save() const;
    bool        Load(const RunSnapshot& s);  // 校验不过返回 false，且不改原状态

private:
    RunState state_{};
    bool     valid_ = false;
};

}  // namespace core
