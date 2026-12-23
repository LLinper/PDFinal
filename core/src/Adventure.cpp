#include "core/Core.h"
#include "core/Content.h"

#include <iterator>

#include "AdventureInternal.h"
#include "Rng.h"

namespace core {

// ---------------------------------------------------------------------------
// 章节蓝图（v0.2：只保留这一张图）
//
// K1 先把拓扑、节点类型和群敌数量落成数据；敌人 ID 是占位：当前内容表
// 只有普通敌0/普通敌1/首领三行，B 的 K2 会把 A–D、虚弱B、小Boss 换成
// 正式 EnemyDef 并改这里的 enemyIds。节点编号是 D1 的 S00～S12。
// ---------------------------------------------------------------------------
const ChapterDef kChapters[] = {
    {
        0, "山道", 13, 1, {0},
        {
            // kind/layer/next[2]/nextCount/encounter
            {0, 0, {1, 3}, 2, {1, {0}}},             // S00 普通敌0：山贼（A）
            {0, 1, {2, kNoNode}, 1, {1, {0}}},        // S01 普通敌1-1：重甲兵（C）
            {0, 2, {5, kNoNode}, 1, {2, {0, 0}}},     // S02 群敌1-2：术士（虚弱）×2
            {0, 1, {4, kNoNode}, 1, {1, {0}}},        // S03 普通敌2-1：术士（B）
            {0, 2, {5, kNoNode}, 1, {1, {0}}},        // S04 普通敌2-2：重甲兵（C）
            {0, 3, {6, kNoNode}, 1, {1, {0}}},        // S05 小BOSS：仍按 Battle 发牌
            {2, 4, {7, 9}, 2, {}},                    // S06 宝箱
            {0, 5, {8, kNoNode}, 1, {1, {0}}},        // S07 普通敌1-3：山贼（A）
            {0, 6, {11, kNoNode}, 1, {3, {0, 0, 0}}}, // S08 群敌1-4：甲虫（D）×3
            {0, 5, {10, kNoNode}, 1, {3, {0, 0, 0}}}, // S09 群敌2-3：甲虫（D）×3
            {0, 6, {11, kNoNode}, 1, {1, {0}}},       // S10 普通敌2-4：山贼（A）
            {3, 7, {12, kNoNode}, 1, {}},              // S11 营火
            {1, 8, {kNoNode, kNoNode}, 0, {1, {2}}},   // S12 首领（保留当前首领=2）
        }
    }
};
const std::uint8_t kChapterCount =
    static_cast<std::uint8_t>(std::size(kChapters));
static_assert(kChapterCount >= 1 && kChapterCount <= 255);

bool IsCombatKind(const std::uint8_t kind) {
    return kind == static_cast<std::uint8_t>(NodeKind::Battle) ||
           kind == static_cast<std::uint8_t>(NodeKind::Boss);
}

RewardChoice DrawTreasureReward(const RelicDef* relics,
                                std::uint16_t relicCount,
                                const RelicId* owned,
                                std::uint8_t ownedCount,
                                std::uint32_t& rngState) {
    RewardChoice reward{};
    reward.kind = RewardKind::Relic;
    if (relics == nullptr || owned == nullptr ||
        relicCount > kMaxRelicDefs) {
        return reward;
    }

    // 先筛出全部合法候选，再洗牌；不按遗物 ID 截断，后加入的内容也有机会出现。
    RelicId candidates[kMaxRelicDefs]{};
    std::uint8_t candidateCount = 0;
    for (std::uint16_t i = 0; i < relicCount; ++i) {
        const RelicDef& relic = relics[i];
        if (relic.obtain != RelicObtain::Treasure) continue;

        bool excluded = false;
        for (std::uint8_t j = 0; j < ownedCount && j < kMaxRelics; ++j) {
            if (owned[j] == relic.id) {
                excluded = true;
                break;
            }
        }
        for (std::uint8_t j = 0; j < candidateCount && !excluded; ++j) {
            if (candidates[j] == relic.id) excluded = true;
        }
        if (!excluded) candidates[candidateCount++] = relic.id;
    }

    Rng rng{rngState};
    for (std::uint8_t i = candidateCount; i > 1; --i) {
        const std::uint8_t j =
            static_cast<std::uint8_t>(rng.Range(i));
        const RelicId temp = candidates[i - 1];
        candidates[i - 1] = candidates[j];
        candidates[j] = temp;
    }
    rngState = rng.state;

    for (std::uint8_t i = 0;
         i < candidateCount && i < kMaxRewardChoices;
         ++i) {
        reward.relics[reward.count++] = candidates[i];
    }
    reward.pending = reward.count > 0;
    return reward;
}

RewardDraw DrawCardReward(const PlayerSetup& player,
                          const std::uint32_t rngState) {
    if (player.characterId >= kCharacterCount) {
        RewardDraw result{};
        result.nextRng = rngState;
        result.code = RunCode::InternalError;
        return result;
    }
    return DrawCardRewardWithCharacter(
        player, kCharacters[player.characterId], rngState);
}

RewardDraw DrawCardRewardWithCharacter(const PlayerSetup& player,
                                       const CharacterDef& character,
                                       const std::uint32_t rngState) {
    RewardDraw result{};
    result.nextRng = rngState;
    if (player.deckCount > kMaxDeck) {
        result.code = RunCode::InternalError;
        return result;
    }
    RewardChoice choice{};
    choice.kind = RewardKind::Card;

    // 牌组已满：自动跳过，不弹出奖励，不消耗随机数。
    if (player.deckCount == kMaxDeck) {
        result.choice = choice;
        return result;
    }

    if (character.poolCount < kMaxRewardChoices ||
        character.poolCount > kMaxPoolCards) {
        result.code = RunCode::InternalError;
        return result;
    }

    CardId pool[kMaxPoolCards]{};
    for (std::uint8_t i = 0; i < character.poolCount; ++i) {
        const CardId card = character.pool[i];
        if (card >= kCardCount) {
            result.code = RunCode::InternalError;
            return result;
        }
        for (std::uint8_t j = 0; j < i; ++j) {
            if (pool[j] == card) {
                result.code = RunCode::InternalError;
                return result;
            }
        }
        pool[i] = card;
    }

    // §9 第 7 条：从传入的随机态继续，用 Fisher–Yates 洗该角色完整卡池。
    Rng rng{rngState};
    for (std::uint8_t i = character.poolCount; i > 1; --i) {
        const std::uint8_t j =
            static_cast<std::uint8_t>(rng.Range(i));
        const CardId temp = pool[i - 1];
        pool[i - 1] = pool[j];
        pool[j] = temp;
    }
    for (std::uint8_t i = 0;
         i < character.poolCount && i < kMaxRewardChoices;
         ++i) {
        choice.cards[choice.count++] = pool[i];
    }
    choice.pending = true;

    result.choice = choice;
    result.nextRng = rng.state;
    return result;
}

RewardDraw DrawRelicRewardWithTable(const RelicDef* relics,
                                    const std::uint16_t relicCount,
                                    const PlayerSetup& player,
                                    const std::uint32_t rngState) {
    RewardDraw result{};
    result.nextRng = rngState;
    if (relics == nullptr || relicCount > kMaxRelicDefs ||
        player.relicCount > kMaxRelics) {
        result.code = RunCode::InternalError;
        return result;
    }

    for (std::uint8_t i = 0; i < player.relicCount; ++i) {
        bool known = false;
        for (std::uint16_t j = 0; j < relicCount && !known; ++j) {
            known = relics[j].id == player.relics[i];
        }
        if (!known) {
            result.code = RunCode::InternalError;
            return result;
        }
        for (std::uint8_t j = 0; j < i; ++j) {
            if (player.relics[i] == player.relics[j]) {
                result.code = RunCode::InternalError;
                return result;
            }
        }
    }

    // 联机与单机一致：遗物槽已满不是“自动跳过”，正常流程不会走到这里。
    if (player.relicCount >= kMaxRelics) {
        result.code = RunCode::InternalError;
        return result;
    }

    // §9 第 6 条：从全部未拥有的宝箱来源中无放回洗牌并取前三。
    std::uint32_t nextRng = rngState;
    const RewardChoice choice = DrawTreasureReward(
        relics, relicCount, player.relics, player.relicCount, nextRng);
    if (choice.count != kMaxRewardChoices) {
        result.code = RunCode::InternalError;
        return result;
    }

    result.choice = choice;
    result.nextRng = nextRng;
    return result;
}

RewardDraw DrawRelicReward(const PlayerSetup& player,
                           const std::uint32_t rngState) {
    return DrawRelicRewardWithTable(kRelics, kRelicCount, player, rngState);
}

TeamRewardDraw DrawTeamRewards(const RewardKind kind,
                               const PlayerSetup* players,
                               const std::uint8_t playerCount,
                               const std::uint32_t rngState) {
    TeamRewardDraw result{};
    result.nextRng = rngState;
    if (players == nullptr || playerCount == 0 || playerCount > 2 ||
        (kind != RewardKind::Card && kind != RewardKind::Relic)) {
        result.code = RunCode::InternalError;
        return result;
    }

    // 固定按下标 0 → 1 顺序生成；中间结果先放局部，任一失败整批不提交。
    RewardChoice offers[kMaxPlayers]{};
    std::uint32_t rng = rngState;
    for (std::uint8_t i = 0; i < playerCount; ++i) {
        const RewardDraw draw =
            kind == RewardKind::Card
                ? DrawCardReward(players[i], rng)
                : DrawRelicReward(players[i], rng);
        if (draw.code != RunCode::Ok) {
            result.code = RunCode::InternalError;
            result.nextRng = rngState;
            return result;
        }
        offers[i] = draw.choice;
        rng = draw.nextRng;
    }

    for (std::uint8_t i = 0; i < playerCount; ++i) {
        result.offers[i] = offers[i];
    }
    result.nextRng = rng;
    return result;
}

const char* ValidateChapter(const ChapterDef& chapter) {
    if (chapter.id >= kChapterCount) return "Invalid chapter id.";
    if (chapter.nodeCount == 0 || chapter.nodeCount > kMaxMapNodes) {
        return "Invalid chapter node count.";
    }
    if (chapter.name == nullptr || chapter.name[0] == '\0') {
        return "Chapter needs a name.";
    }
    if (chapter.entryCount == 0 || chapter.entryCount > kMaxChapterEntries) {
        return "Invalid chapter entry count.";
    }

    bool isEntry[kMaxMapNodes]{};
    for (std::uint8_t i = 0; i < chapter.entryCount; ++i) {
        const std::uint8_t entry = chapter.entries[i];
        if (entry >= chapter.nodeCount || isEntry[entry]) {
            return "Invalid or duplicate chapter entry.";
        }
        isEntry[entry] = true;
    }

    std::uint8_t bossCount = 0;
    for (std::uint8_t i = 0; i < chapter.nodeCount; ++i) {
        const NodeDef& node = chapter.nodes[i];
        if (node.kind > static_cast<std::uint8_t>(NodeKind::Rest)) {
            return "Invalid node kind.";
        }
        if (node.nextCount > 2) {
            return "A node has more than two successors.";
        }
        for (std::uint8_t j = 0; j < node.nextCount; ++j) {
            if (node.next[j] >= chapter.nodeCount || node.next[j] == i) {
                return "Invalid node successor.";
            }
            for (std::uint8_t k = 0; k < j; ++k) {
                if (node.next[k] == node.next[j]) {
                    return "Duplicate node successor.";
                }
            }
        }
        const bool combat = IsCombatKind(node.kind);
        if (combat) {
            if (node.encounter.enemyCount == 0 ||
                node.encounter.enemyCount > kMaxEncounterEnemies) {
                return "Invalid encounter enemy count.";
            }
            for (std::uint8_t j = 0; j < node.encounter.enemyCount; ++j) {
                if (node.encounter.enemyIds[j] >= kEnemyCount) {
                    return "Encounter references an unknown enemy.";
                }
            }
        } else if (node.encounter.enemyCount != 0) {
            return "Non-combat node must not have an encounter.";
        }
        if (node.kind == static_cast<std::uint8_t>(NodeKind::Boss)) {
            if (node.nextCount != 0) return "Boss node must be terminal.";
            ++bossCount;
        } else if (node.nextCount == 0) {
            return "Only the boss node may be terminal.";
        }
    }
    if (bossCount != 1) return "Chapter needs exactly one boss.";

    // Kahn 拓扑排序：有向环必须拒绝，即使环上节点还有另一条路能到 Boss。
    std::uint8_t indegree[kMaxMapNodes]{};
    for (std::uint8_t i = 0; i < chapter.nodeCount; ++i) {
        for (std::uint8_t j = 0; j < chapter.nodes[i].nextCount; ++j) {
            ++indegree[chapter.nodes[i].next[j]];
        }
    }
    std::uint8_t topo[kMaxMapNodes]{};
    std::uint8_t topoCount = 0;
    for (std::uint8_t i = 0; i < chapter.nodeCount; ++i) {
        if (indegree[i] == 0) topo[topoCount++] = i;
    }
    for (std::uint8_t head = 0; head < topoCount; ++head) {
        const NodeDef& node = chapter.nodes[topo[head]];
        for (std::uint8_t j = 0; j < node.nextCount; ++j) {
            if (--indegree[node.next[j]] == 0) {
                topo[topoCount++] = node.next[j];
            }
        }
    }
    if (topoCount != chapter.nodeCount) return "Chapter graph has a cycle.";

    // 从入口出发检查可达性。非 Boss 必有后继、只有 Boss 是终点；
    // 之后所有节点都能到达 Boss，因此环上节点会被“不能到 Boss”一起拒掉。
    bool reached[kMaxMapNodes]{};
    std::uint8_t queue[kMaxMapNodes]{};
    std::uint8_t head = 0;
    std::uint8_t tail = 0;
    for (std::uint8_t i = 0; i < chapter.entryCount; ++i) {
        reached[chapter.entries[i]] = true;
        queue[tail++] = chapter.entries[i];
    }
    while (head < tail) {
        const NodeDef& node = chapter.nodes[queue[head++]];
        for (std::uint8_t j = 0; j < node.nextCount; ++j) {
            const std::uint8_t next = node.next[j];
            if (!reached[next]) {
                reached[next] = true;
                queue[tail++] = next;
            }
        }
    }
    for (std::uint8_t i = 0; i < chapter.nodeCount; ++i) {
        if (!reached[i]) return "Chapter has an unreachable node.";
    }

    bool canReachBoss[kMaxMapNodes]{};
    for (std::uint8_t i = 0; i < chapter.nodeCount; ++i) {
        if (chapter.nodes[i].kind ==
            static_cast<std::uint8_t>(NodeKind::Boss)) {
            canReachBoss[i] = true;
        }
    }
    bool changed = true;
    while (changed) {
        changed = false;
        for (std::uint8_t i = 0; i < chapter.nodeCount; ++i) {
            if (canReachBoss[i]) continue;
            const NodeDef& node = chapter.nodes[i];
            for (std::uint8_t j = 0; j < node.nextCount; ++j) {
                if (canReachBoss[node.next[j]]) {
                    canReachBoss[i] = true;
                    changed = true;
                    break;
                }
            }
        }
    }
    for (std::uint8_t i = 0; i < chapter.nodeCount; ++i) {
        if (!canReachBoss[i]) return "A node cannot reach the boss.";
    }
    return nullptr;
}

namespace {

// FNV-1a：按照固定字节顺序折叠一个整数
void HashValue(std::uint32_t& hash,
               std::uint32_t value,
               std::uint8_t byteCount) {
    for (std::uint8_t i = 0; i < byteCount; ++i) {
        hash ^= value & 0xFFu;
        hash *= 16777619u;
        value >>= 8;
    }
}

}  // namespace

// 即使收到非法快照，也只读数组容量内的元素；原始计数仍参与校验。
std::uint32_t RunChecksum(const RunState& state) {
    std::uint32_t hash = 2166136261u;

    // 章 / 角色属性
    HashValue(hash, state.chapterId, 1);
    HashValue(hash, state.characterId, 1);
    HashValue(hash, static_cast<std::uint16_t>(state.hp), 2);
    HashValue(hash, static_cast<std::uint16_t>(state.maxHp), 2);

    // 完整牌组
    HashValue(hash, state.deckCount, 2);
    for (std::uint16_t i = 0; i < state.deckCount && i < kMaxDeck; ++i) {
        HashValue(hash, state.deck[i], 2);
    }

    // 遗物
    HashValue(hash, state.relicCount, 1);
    for (std::uint8_t i = 0; i < state.relicCount && i < kMaxRelics; ++i) {
        HashValue(hash, state.relics[i], 2);
    }

    // 地图节点
    HashValue(hash, state.nodeCount, 1);
    for (std::uint8_t i = 0; i < state.nodeCount && i < kMaxMapNodes; ++i) {
        const MapNode& node = state.nodes[i];

        HashValue(hash, node.kind, 1);
        HashValue(hash, node.layer, 1);
        HashValue(hash, node.nextCount, 1);

        for (std::uint8_t j = 0; j < node.nextCount && j < std::size(node.next); ++j) {
            HashValue(hash, node.next[j], 1);
        }

        HashValue(hash, node.encounter.enemyCount, 1);
        for (std::uint8_t j = 0;
             j < node.encounter.enemyCount && j < kMaxEncounterEnemies; ++j) {
            HashValue(hash, node.encounter.enemyIds[j], 2);
        }

        HashValue(hash, node.cleared ? 1u : 0u, 1);
    }

    HashValue(hash, state.currentNode, 1);

    // 奖励状态
    HashValue(hash, state.reward.pending ? 1u : 0u, 1);

    if (state.reward.pending) {
        HashValue(hash,
            static_cast<std::uint8_t>(state.reward.kind), 1);

        HashValue(hash, state.reward.count, 1);

        for (std::uint8_t i = 0;
             i < state.reward.count && i < kMaxRewardChoices; ++i) {
            if (state.reward.kind == RewardKind::Card) {
                HashValue(hash, state.reward.cards[i], 2);
            } else {
                HashValue(hash, state.reward.relics[i], 2);
            }
        }
    }

    // 冒险统计
    HashValue(hash, state.stats.battlesWon, 2);
    HashValue(hash, state.stats.roundsPlayed, 2);

    // 冒险结果及随机状态
    HashValue(hash, static_cast<std::uint8_t>(state.outcome), 1);
    HashValue(hash, state.rngState, 4);

    return hash;
}

namespace {

// 检查冒险进度：当前节点必须能从某个入口沿“已清节点”走到；
// 所有已清节点必须是这条链，不能多清另一条分支。
static bool ValidateMapProgress(const RunState& state) {
    if (state.chapterId >= kChapterCount) return false;
    const ChapterDef& chapter = kChapters[state.chapterId];
    const std::uint8_t nodeCount = state.nodeCount;

    if (state.currentNode == kNoNode) {
        for (std::uint8_t i = 0; i < nodeCount; ++i) {
            if (state.nodes[i].cleared) return false;
        }
        return true;
    }
    if (state.currentNode >= nodeCount) return false;

    bool onChain[kMaxMapNodes]{};
    std::uint8_t chainCount = 0;
    auto isEntry = [&chapter](const std::uint8_t node) {
        for (std::uint8_t i = 0; i < chapter.entryCount; ++i) {
            if (chapter.entries[i] == node) return true;
        }
        return false;
    };
    auto clearedPredecessor = [&state, nodeCount](const std::uint8_t target) {
        int found = -1;
        for (std::uint8_t i = 0; i < nodeCount; ++i) {
            if (!state.nodes[i].cleared) continue;
            for (std::uint8_t j = 0; j < state.nodes[i].nextCount; ++j) {
                if (state.nodes[i].next[j] == target) {
                    if (found != -1) return -2;  // 两条已清分支汇合：不可能是单一路径
                    found = static_cast<int>(i);
                }
            }
        }
        return found;
    };

    int cursor = state.currentNode;
    if (!state.nodes[state.currentNode].cleared) {
        const int pred = clearedPredecessor(state.currentNode);
        if (pred == -2) return false;
        if (pred == -1) {
            if (!isEntry(state.currentNode)) return false;
            for (std::uint8_t i = 0; i < nodeCount; ++i) {
                if (state.nodes[i].cleared) return false;
            }
            return true;
        }
        cursor = pred;
    }

    while (cursor >= 0) {
        const std::uint8_t node = static_cast<std::uint8_t>(cursor);
        if (node >= nodeCount || !state.nodes[node].cleared || onChain[node]) {
            return false;
        }
        onChain[node] = true;
        ++chainCount;
        const int pred = clearedPredecessor(node);
        if (pred == -2) return false;
        if (pred == -1) {
            if (!isEntry(node)) return false;
            break;
        }
        cursor = pred;
    }

    for (std::uint8_t i = 0; i < nodeCount; ++i) {
        if (state.nodes[i].cleared != onChain[i]) return false;
    }
    return chainCount > 0;
}

// 运行中的节点必须与章节蓝图完全一致（有效内容；槽外残留不看）。
static bool MatchesBlueprint(const MapNode& node, const NodeDef& def) {
    if (node.kind != def.kind || node.layer != def.layer ||
        node.nextCount != def.nextCount ||
        node.encounter.enemyCount != def.encounter.enemyCount) {
        return false;
    }
    for (std::uint8_t i = 0; i < def.nextCount; ++i) {
        if (node.next[i] != def.next[i]) return false;
    }
    for (std::uint8_t i = 0; i < def.encounter.enemyCount; ++i) {
        if (node.encounter.enemyIds[i] != def.encounter.enemyIds[i]) return false;
    }
    return true;
}

// 检查冒险状态是否合法
static bool ValidateRunState(const RunState& state) {
    // 1. 章 / 角色 / 内容表
    if (state.chapterId >= kChapterCount) return false;
    const ChapterDef& chapter = kChapters[state.chapterId];
    if (ValidateChapter(chapter) != nullptr) return false;
    if (state.characterId >= kCharacterCount) return false;
    const CharacterDef& character = kCharacters[state.characterId];

    // 2. 血量
    if (state.maxHp != character.maxHp ||
        state.hp < 0 ||
        state.hp > state.maxHp) {
        return false;
    }

    // 3. 容量
    if (state.deckCount < character.starterCount ||
        state.deckCount > kMaxDeck ||
        state.relicCount > kMaxRelics ||
        state.nodeCount != chapter.nodeCount ||
        state.nodeCount > kMaxMapNodes ||
        state.reward.count > kMaxRewardChoices) {
        return false;
    }

    // 4. 卡牌 ID 及角色卡池
    for (std::uint16_t i = 0; i < state.deckCount; ++i) {
        const CardId card = state.deck[i];
        if (card >= kCardCount) return false;
        bool found = false;
        for (std::uint8_t j = 0; j < character.poolCount; ++j) {
            if (character.pool[j] == card) {
                found = true;
                break;
            }
        }
        if (!found) return false;
    }

    // 5. 遗物 ID 和重复遗物
    for (std::uint8_t i = 0; i < state.relicCount; ++i) {
        if (state.relics[i] >= kRelicCount) return false;
        for (std::uint8_t j = 0; j < i; ++j) {
            if (state.relics[i] == state.relics[j]) return false;
        }
    }
    std::uint8_t initialRelicCount = 0;
    for (std::uint16_t i = 0; i < kRelicCount; ++i) {
        if (kRelics[i].obtain != RelicObtain::Initial) continue;
        ++initialRelicCount;
        bool found = false;
        for (std::uint8_t j = 0; j < state.relicCount; ++j) {
            if (state.relics[j] == kRelics[i].id) {
                found = true;
                break;
            }
        }
        if (!found) return false;
    }

    // 6. 节点静态内容、类型、后继和遭遇必须与蓝图一致
    std::uint8_t bossIndex = kNoNode;
    for (std::uint8_t i = 0; i < state.nodeCount; ++i) {
        if (!MatchesBlueprint(state.nodes[i], chapter.nodes[i])) return false;
        if (chapter.nodes[i].kind ==
            static_cast<std::uint8_t>(NodeKind::Boss)) {
            bossIndex = i;
        }
    }
    if (bossIndex == kNoNode) return false;

    // 7. 当前节点及通用地图进度（不是固定 8 节点路径）
    if (state.currentNode != kNoNode &&
        state.currentNode >= state.nodeCount) {
        return false;
    }
    if (!ValidateMapProgress(state)) return false;

    // 8. 冒险结果
    if (state.outcome != RunOutcome::Ongoing &&
        state.outcome != RunOutcome::Victory &&
        state.outcome != RunOutcome::Defeat) {
        return false;
    }
    if (state.outcome == RunOutcome::Defeat) {
        if (state.hp != 0 || state.currentNode == kNoNode) return false;
        const MapNode& node = state.nodes[state.currentNode];
        if (node.cleared || !IsCombatKind(node.kind)) return false;
    } else if (state.hp <= 0) {
        return false;
    }
    if (state.nodes[bossIndex].cleared !=
        (state.outcome == RunOutcome::Victory)) {
        return false;
    }
    if (state.outcome == RunOutcome::Victory &&
        state.currentNode != bossIndex) {
        return false;
    }

    // 9. 统计：只数真正打完的战斗；营火、宝箱不算胜场
    std::uint16_t battlesWon = 0;
    std::uint8_t treasuresCleared = 0;
    for (std::uint8_t i = 0; i < state.nodeCount; ++i) {
        if (!state.nodes[i].cleared) continue;
        if (state.nodes[i].kind ==
            static_cast<std::uint8_t>(NodeKind::Treasure)) {
            ++treasuresCleared;
        } else if (IsCombatKind(state.nodes[i].kind)) {
            ++battlesWon;
        }
    }
    if (state.stats.battlesWon != battlesWon) return false;

    // 10. 奖励状态
    if (state.reward.pending) {
        if (state.reward.count != kMaxRewardChoices ||
            state.currentNode == kNoNode ||
            state.outcome != RunOutcome::Ongoing) {
            return false;
        }
        const MapNode& node = state.nodes[state.currentNode];
        if (!node.cleared) return false;
        if (state.reward.kind == RewardKind::Card) {
            // 牌组满 40 时 ApplyBattleResult 不发奖励；正常状态不应再有待选牌。
            // 有奖励也必须是完整的三选一，不能是职业池只生出一张的残缺快照。
            if (node.kind != static_cast<std::uint8_t>(NodeKind::Battle) ||
                state.deckCount >= kMaxDeck ||
                character.poolCount < kMaxRewardChoices) {
                return false;
            }
            for (std::uint8_t i = 0; i < state.reward.count; ++i) {
                const CardId card = state.reward.cards[i];
                if (card >= kCardCount) return false;
                bool found = false;
                for (std::uint8_t j = 0; j < character.poolCount; ++j) {
                    if (character.pool[j] == card) {
                        found = true;
                        break;
                    }
                }
                if (!found) return false;
                for (std::uint8_t j = 0; j < i; ++j) {
                    if (state.reward.cards[j] == card) return false;
                }
            }
        } else if (state.reward.kind == RewardKind::Relic) {
            if (node.kind != static_cast<std::uint8_t>(NodeKind::Treasure) ||
                state.reward.count != kMaxRewardChoices ||
                state.relicCount >= kMaxRelics) {
                return false;
            }
            for (std::uint8_t i = 0; i < state.reward.count; ++i) {
                const RelicId relic = state.reward.relics[i];
                if (relic >= kRelicCount ||
                    kRelics[relic].obtain != RelicObtain::Treasure) {
                    return false;
                }
                for (std::uint8_t j = 0; j < state.relicCount; ++j) {
                    if (state.relics[j] == relic) return false;
                }
                for (std::uint8_t j = 0; j < i; ++j) {
                    if (state.reward.relics[j] == relic) return false;
                }
            }
        } else {
            return false;
        }
    } else if (state.reward.count != 0) {
        return false;
    }

    // 11. 宝箱与遗物数量：S1 起每个宝箱可领取一件或跳过，所以非初始遗物数
    // 只受已清宝箱数约束，不再是“清一个必须拿一个”的等式；但多出的遗物
    // 必须都是宝箱来源，不能凭空获得成品遗物。
    for (std::uint8_t i = 0; i < state.relicCount; ++i) {
        if (kRelics[state.relics[i]].obtain != RelicObtain::Initial &&
            kRelics[state.relics[i]].obtain != RelicObtain::Treasure) {
            return false;
        }
    }
    std::uint8_t maxRelicCount =
        static_cast<std::uint8_t>(initialRelicCount + treasuresCleared);
    if (state.reward.pending && state.reward.kind == RewardKind::Relic) {
        if (treasuresCleared == 0) return false;
        --maxRelicCount;
    }
    if (state.relicCount < initialRelicCount ||
        state.relicCount > maxRelicCount) {
        return false;
    }
    if (state.currentNode != kNoNode) {
        const MapNode& current = state.nodes[state.currentNode];
        const bool instantNode =
            current.kind == static_cast<std::uint8_t>(NodeKind::Treasure) ||
            current.kind == static_cast<std::uint8_t>(NodeKind::Rest);
        if (instantNode && !current.cleared) return false;
    }
    return true;
}

}  // namespace

Adventure Adventure::Create(std::uint8_t characterId, std::uint32_t seed) {
    Adventure adventure;

    if (ValidateContent() != nullptr || characterId >= kCharacterCount ||
        kChapterCount == 0 || ValidateChapter(kChapters[0]) != nullptr) {
        return {};
    }

    RunState& state = adventure.state_;
    const CharacterDef& character = kCharacters[characterId];
    const ChapterDef& chapter = kChapters[0];

    // 从角色表读取血量和初始牌组
    state.characterId = characterId;
    state.chapterId = 0;
    state.hp = character.maxHp;
    state.maxHp = character.maxHp;
    state.deckCount = character.starterCount;

    for (std::uint16_t i = 0; i < state.deckCount; ++i) {
        state.deck[i] = character.starterDeck[i];
    }

    // §9 第 1 条：从后往前洗初始牌组，下一场战斗从洗牌后的随机态继续。
    Rng rng{seed};
    for (std::uint16_t i = state.deckCount; i > 1; --i) {
        const std::uint16_t j =
            static_cast<std::uint16_t>(rng.Range(i));
        const CardId temp = state.deck[i - 1];
        state.deck[i - 1] = state.deck[j];
        state.deck[j] = temp;
    }
    state.rngState = rng.state;

    // 按内容表顺序加入所有初始遗物
    for (std::uint16_t i = 0; i < kRelicCount; ++i) {
        if (kRelics[i].obtain == RelicObtain::Initial) {
            if (state.relicCount >= kMaxRelics) return {};
            state.relics[state.relicCount++] = kRelics[i].id;
        }
    }

    // 地图从 ChapterDef 拷贝：内容是蓝图，cleared 是本轮进度。
    state.nodeCount = chapter.nodeCount;
    for (std::uint8_t i = 0; i < chapter.nodeCount; ++i) {
        const NodeDef& def = chapter.nodes[i];
        MapNode& node = state.nodes[i];
        node.kind = def.kind;
        node.layer = def.layer;
        node.next[0] = def.next[0];
        node.next[1] = def.next[1];
        node.nextCount = def.nextCount;
        node.encounter = def.encounter;
        node.cleared = false;
    }

    adventure.valid_ = true;
    return adventure;
}

bool Adventure::IsValid() const {
    return valid_;
}

RunResult Adventure::EnterNode(std::uint8_t nodeIndex) {
    // 检查冒险对象是否有效
    if (!valid_) {
        return {RunCode::InternalError};
    }

    // 冒险结束后禁止继续进入节点
    if (state_.outcome != RunOutcome::Ongoing) {
        return {RunCode::RunOver};
    }

    // 存在待领取奖励时禁止进入下一节点
    if (state_.reward.pending) {
        return {RunCode::NotPending};
    }

    // 检查目标节点编号
    if (nodeIndex >= state_.nodeCount) {
        return {RunCode::IndexOutOfRange};
    }

    // 已完成的节点不能重复进入
    if (state_.nodes[nodeIndex].cleared) {
        return {RunCode::NodeNotReachable};
    }

    // 判断目标节点是否可达
    bool reachable = false;

    if (state_.currentNode == kNoNode) {
        const ChapterDef& chapter = kChapters[state_.chapterId];
        for (std::uint8_t i = 0; i < chapter.entryCount; ++i) {
            if (chapter.entries[i] == nodeIndex) {
                reachable = true;
                break;
            }
        }
    } else {
        const MapNode& current = state_.nodes[state_.currentNode];

        // 当前节点未完成时禁止前进
        if (!current.cleared) {
            return {RunCode::NodeNotReachable};
        }

        // 检查目标节点是否为当前节点的后继
        for (std::uint8_t i = 0; i < current.nextCount; ++i) {
            if (current.next[i] == nodeIndex) {
                reachable = true;
                break;
            }
        }
    }

    if (!reachable) {
        return {RunCode::NodeNotReachable};
    }

    MapNode& node = state_.nodes[nodeIndex];

    // 进入宝箱节点时生成遗物候选；D1 要求每张宝箱对每名玩家都有 3 个合法候选。
    if (node.kind == static_cast<std::uint8_t>(NodeKind::Treasure)) {
        PlayerSetup setup{};
        setup.characterId = state_.characterId;
        setup.relicCount = state_.relicCount;
        for (std::uint8_t i = 0; i < state_.relicCount; ++i) {
            setup.relics[i] = state_.relics[i];
        }

        const RewardDraw draw =
            DrawRelicReward(setup, state_.rngState);
        if (draw.code != RunCode::Ok ||
            draw.choice.count != kMaxRewardChoices) {
            return {RunCode::InternalError};
        }
        state_.rngState = draw.nextRng;
        state_.reward = draw.choice;
        node.cleared = true;
    }

    // 营火：立即回复 1/7 最大生命，封顶 maxHp；节点随即完成，不产生奖励。
    if (node.kind == static_cast<std::uint8_t>(NodeKind::Rest)) {
        const int healed = static_cast<int>(state_.hp) +
                           OneSeventhRecovery(state_.maxHp);
        state_.hp = static_cast<std::int16_t>(
            healed > state_.maxHp ? state_.maxHp : healed);
        node.cleared = true;
    }

    // 更新当前节点
    state_.currentNode = nodeIndex;

    return {RunCode::Ok};
}

BattleConfig Adventure::MakeBattleConfig() const {
    BattleConfig config{};

    // 检查冒险是否处于有效状态
    if (!valid_ || state_.outcome != RunOutcome::Ongoing) {
        return {};
    }

    // 检查是否已进入合法节点
    if (state_.currentNode == kNoNode ||
        state_.currentNode >= state_.nodeCount) {
        return {};
    }

    // 存在待领取奖励时不能创建战斗
    if (state_.reward.pending) {
        return {};
    }

    const MapNode& node = state_.nodes[state_.currentNode];

    // 已完成的节点不能再次创建战斗
    if (node.cleared) {
        return {};
    }

    // 只有普通战斗和首领节点可以创建战斗
    if (node.kind != static_cast<std::uint8_t>(NodeKind::Battle) &&
        node.kind != static_cast<std::uint8_t>(NodeKind::Boss)) {
        return {};
    }

    // 当前节点的整组遭遇照搬；不再按节点下标写死某一种敌人。
    const EncounterDef& encounter = node.encounter;
    if (encounter.enemyCount == 0 ||
        encounter.enemyCount > kMaxEncounterEnemies ||
        encounter.enemyCount > kMaxEnemies) {
        return {};
    }
    for (std::uint8_t i = 0; i < encounter.enemyCount; ++i) {
        if (encounter.enemyIds[i] >= kEnemyCount) return {};
    }

    // 检查玩家数据是否合法
    if (state_.hp <= 0 ||
        state_.hp > state_.maxHp ||
        state_.deckCount > kMaxDeck ||
        state_.relicCount > kMaxRelics) {
        return {};
    }

    // 单机冒险：一个玩家，对当前遭遇的 1～3 个敌人
    config.playerCount = 1;
    config.enemyCount = encounter.enemyCount;
    for (std::uint8_t i = 0; i < encounter.enemyCount; ++i) {
        config.enemyIds[i] = encounter.enemyIds[i];
    }

    PlayerSetup& player = config.players[0];

    // 继承角色和血量
    player.characterId = state_.characterId;
    player.hp = state_.hp;

    // 继承完整牌组
    player.deckCount = state_.deckCount;

    for (std::uint16_t i = 0; i < state_.deckCount; ++i) {
        player.deck[i] = state_.deck[i];
    }

    // 继承已有遗物
    player.relicCount = state_.relicCount;

    for (std::uint8_t i = 0; i < state_.relicCount; ++i) {
        player.relics[i] = state_.relics[i];
    }

    return config;
}

RunResult Adventure::ApplyBattleResult(const BattleState& final) {
    // 检查冒险对象是否有效
    if (!valid_) {
        return {RunCode::InternalError};
    }

    // 冒险结束后不能再次结算
    if (state_.outcome != RunOutcome::Ongoing) {
        return {RunCode::RunOver};
    }

    // 存在未领取奖励时不能再次结算
    if (state_.reward.pending) {
        return {RunCode::NotPending};
    }

    // 检查当前节点是否合法
    if (state_.currentNode == kNoNode ||
        state_.currentNode >= state_.nodeCount) {
        return {RunCode::NotPending};
    }

    MapNode& node = state_.nodes[state_.currentNode];

    // 只能结算尚未完成的战斗节点
    if (node.cleared ||
        (node.kind != static_cast<std::uint8_t>(NodeKind::Battle) &&
         node.kind != static_cast<std::uint8_t>(NodeKind::Boss))) {
        return {RunCode::NotPending};
    }

    // 战斗尚未结束时不能结算
    if (final.phase != Phase::BattleOver ||
        final.outcome == Outcome::Ongoing) {
        return {RunCode::NotPending};
    }

    // 检查战斗结果是否合法
    if (final.outcome != Outcome::Victory &&
        final.outcome != Outcome::Defeat) {
        return {RunCode::InternalError};
    }

    // 检查战斗配置是否与当前节点对应
    const BattleConfig config = MakeBattleConfig();

    if (config.playerCount != 1 ||
        config.enemyCount == 0 ||
        config.enemyCount > kMaxEncounterEnemies ||
        final.playerCount != config.playerCount ||
        final.enemyCount != config.enemyCount ||
        final.actorCount !=
            static_cast<std::uint8_t>(config.playerCount + config.enemyCount)) {
        return {RunCode::InternalError};
    }

    const ActorState& player = final.actors[kPlayerActorBase];

    // 检查玩家身份及血量
    if (player.kind != ActorKind::Player ||
        player.characterId != state_.characterId ||
        player.maxHp != state_.maxHp ||
        player.hp < 0 ||
        player.hp > state_.maxHp) {
        return {RunCode::InternalError};
    }

    // 每个敌人槽都要与当前遭遇的 ID 和血量范围一致（顺序、身份都不许换）。
    for (std::uint8_t i = 0; i < config.enemyCount; ++i) {
        const ActorState& enemy = final.actors[kEnemyActorBase + i];
        const std::uint16_t enemyId = config.enemyIds[i];
        if (enemy.kind != ActorKind::Enemy ||
            enemy.enemyId != enemyId ||
            enemy.maxHp != kEnemies[enemyId].maxHp ||
            enemy.hp < 0 ||
            enemy.hp > enemy.maxHp) {
            return {RunCode::InternalError};
        }
    }

    // 检查血量与战斗结果是否一致
    if (final.outcome == Outcome::Victory) {
        if (player.hp <= 0) return {RunCode::InternalError};
        for (std::uint8_t i = 0; i < config.enemyCount; ++i) {
            if (final.actors[kEnemyActorBase + i].hp != 0) {
                return {RunCode::InternalError};
            }
        }
    }

    if (final.outcome == Outcome::Defeat && player.hp != 0) {
        return {RunCode::InternalError};
    }

    // 生成临时奖励，避免失败时修改冒险状态
    RewardChoice reward{};
    std::uint32_t nextRng = final.rngState;

    // 普通战斗胜利且牌组未满时生成卡牌奖励
    if (final.outcome == Outcome::Victory &&
        node.kind == static_cast<std::uint8_t>(NodeKind::Battle) &&
        state_.deckCount < kMaxDeck) {
        PlayerSetup setup{};
        setup.characterId = state_.characterId;
        setup.deckCount = state_.deckCount;
        const RewardDraw draw = DrawCardReward(setup, final.rngState);
        if (draw.code != RunCode::Ok) {
            return {RunCode::InternalError};
        }
        reward = draw.choice;
        nextRng = draw.nextRng;
    }

    // 回写血量、随机状态及奖励
    state_.hp = player.hp;
    state_.rngState = nextRng;
    state_.reward = reward;

    // 累计回合数，防止 uint16_t 溢出
    const std::uint32_t rounds =
        static_cast<std::uint32_t>(state_.stats.roundsPlayed) +
        final.round;

    state_.stats.roundsPlayed = static_cast<std::uint16_t>(
        rounds > 65535u ? 65535u : rounds);

    // 战斗失败，直接结束冒险
    if (final.outcome == Outcome::Defeat) {
        state_.outcome = RunOutcome::Defeat;
        return {RunCode::Ok};
    }

    // 战斗胜利
    ++state_.stats.battlesWon;
    node.cleared = true;

    // 首领胜利后直接通关
    if (node.kind == static_cast<std::uint8_t>(NodeKind::Boss)) {
        state_.outcome = RunOutcome::Victory;
    }

    return {RunCode::Ok};
}

RunResult Adventure::ChooseReward(std::uint8_t index) {
    // 检查冒险对象是否有效
    if (!valid_) {
        return {RunCode::InternalError};
    }

    // 冒险结束后不能领取奖励
    if (state_.outcome != RunOutcome::Ongoing) {
        return {RunCode::RunOver};
    }

    // 检查是否存在待领取奖励
    if (!state_.reward.pending) {
        return {RunCode::NotPending};
    }

    // v0.2 的待选奖励固定三选一；不存在 1～2 个候选的正常流程。
    if (state_.reward.count != kMaxRewardChoices) {
        return {RunCode::InternalError};
    }

    // 检查奖励下标
    if (index >= state_.reward.count) {
        return {RunCode::IndexOutOfRange};
    }

    // 领取卡牌奖励
    if (state_.reward.kind == RewardKind::Card) {
        const CardId card = state_.reward.cards[index];

        // 牌组已满时不会生成待选牌奖励；不存在从满牌组状态“领取但不追加”的路径。
        if (card >= kCardCount ||
            state_.deckCount >= kMaxDeck) {
            return {RunCode::InternalError};
        }

        state_.deck[state_.deckCount++] = card;
    } else if (state_.reward.kind == RewardKind::Relic) {
        // 领取遗物奖励
        const RelicId relic = state_.reward.relics[index];

        // 检查遗物 ID 和遗物容量
        if (relic >= kRelicCount ||
            state_.relicCount >= kMaxRelics) {
            return {RunCode::InternalError};
        }

        // 必须是宝箱来源的遗物
        if (kRelics[relic].obtain != RelicObtain::Treasure) {
            return {RunCode::InternalError};
        }

        // 检查是否已经拥有该遗物
        for (std::uint8_t i = 0; i < state_.relicCount; ++i) {
            if (state_.relics[i] == relic) {
                return {RunCode::InternalError};
            }
        }

        // 添加遗物
        state_.relics[state_.relicCount++] = relic;
    } else {
        return {RunCode::InternalError};
    }

    // 清除已经领取的奖励
    state_.reward = RewardChoice{};

    return {RunCode::Ok};
}

RunResult Adventure::SkipReward() {
    if (!valid_) {
        return {RunCode::InternalError};
    }
    if (state_.outcome != RunOutcome::Ongoing) {
        return {RunCode::RunOver};
    }
    if (!state_.reward.pending) {
        return {RunCode::NotPending};
    }
    if (state_.reward.count != kMaxRewardChoices) {
        return {RunCode::InternalError};
    }
    if (state_.reward.kind == RewardKind::Card) {
        if (state_.deckCount >= kMaxDeck) {
            return {RunCode::InternalError};
        }
    } else if (state_.reward.kind == RewardKind::Relic) {
        if (state_.relicCount >= kMaxRelics) {
            return {RunCode::InternalError};
        }
    } else {
        return {RunCode::InternalError};
    }

    // 跳过是正式选择：不追加卡牌或遗物，也不改运行中的随机状态。
    state_.reward = RewardChoice{};
    return {RunCode::Ok};
}

// 返回冒险状态的只读引用
const RunState& Adventure::State() const {
    return state_;
}

// 保存冒险快照
RunSnapshot Adventure::Save() const {
    // 无效冒险对象不生成有效快照
    if (!valid_) {
        return {};
    }

    RunSnapshot snapshot{};

    snapshot.version = kSnapshotVersion;
    snapshot.state = state_;
    snapshot.checksum = RunChecksum(snapshot.state);

    return snapshot;
}

// 加载冒险快照
bool Adventure::Load(const RunSnapshot& snapshot) {
    // 检查快照版本
    if (snapshot.version != kSnapshotVersion) {
        return false;
    }

    // 检查内容表
    if (ValidateContent() != nullptr) {
        return false;
    }

    // 检查冒险状态是否合法
    if (!ValidateRunState(snapshot.state)) {
        return false;
    }

    // 检查快照校验和
    if (snapshot.checksum != RunChecksum(snapshot.state)) {
        return false;
    }

    // 全部校验通过后恢复冒险状态
    state_ = snapshot.state;
    valid_ = true;

    return true;
}

}  // namespace core
