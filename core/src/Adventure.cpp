#include "core/Core.h"
#include "core/Content.h"
#include "Rng.h"

namespace core {
namespace{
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

// 计算冒险状态的校验和
std::uint32_t RunChecksum(const RunState& state) {

    std::uint32_t hash = 2166136261u;

    // 角色属性
    HashValue(hash, state.characterId, 1);
    HashValue(hash, static_cast<std::uint16_t>(state.hp), 2);
    HashValue(hash, static_cast<std::uint16_t>(state.maxHp), 2);

    // 完整牌组
    HashValue(hash, state.deckCount, 2);

    for (std::uint16_t i = 0; i < state.deckCount; ++i) {
        HashValue(hash, state.deck[i], 2);
    }

    // 遗物
    HashValue(hash, state.relicCount, 1);
    for (std::uint8_t i = 0; i < state.relicCount; ++i) {
        HashValue(hash, state.relics[i], 2);
    }

    // 地图节点
    HashValue(hash, state.nodeCount, 1);

    for (std::uint8_t i = 0; i < state.nodeCount; ++i) {

        const MapNode& node = state.nodes[i];

        HashValue(hash, node.kind, 1);
        HashValue(hash, node.layer, 1);
        HashValue(hash, node.nextCount, 1);

        for (std::uint8_t j = 0; j < node.nextCount; ++j) {
            HashValue(hash, node.next[j], 1);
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

        for (std::uint8_t i = 0; i < state.reward.count; ++i) {

            if (state.reward.kind == RewardKind::Card) {
                HashValue(hash, state.reward.cards[i], 2);
            }
            else {
                HashValue(hash, state.reward.relics[i], 2);
            }
        }
    }

    // 冒险统计
    HashValue(hash, state.stats.battlesWon, 2);
    HashValue(hash, state.stats.roundsPlayed, 2);

    HashValue(hash,static_cast<std::uint32_t>(state.stats.damageDealt), 4);

    // 冒险结果及随机状态
    HashValue(hash,static_cast<std::uint8_t>(state.outcome), 1);

    HashValue(hash, state.rngState, 4);

    return hash;
}
// 检查冒险状态是否合法
// 检查冒险进度是否符合固定地图路径
static bool ValidateMapProgress(const RunState& state) {

    // 尚未进入地图时，所有节点均应未完成
    if (state.currentNode == kNoNode) {

        for (std::uint8_t i = 0; i < state.nodeCount; ++i) {
            if (state.nodes[i].cleared) {
                return false;
            }
        }

        return true;
    }

    // 四条可能的完整章节路径
    const std::uint8_t paths[4][6] = {
        {0, 2, 3, 5, 6, 7},
        {0, 2, 4, 5, 6, 7},
        {1, 2, 3, 5, 6, 7},
        {1, 2, 4, 5, 6, 7}
    };

    // 检查是否符合任意一条路径
    for (std::uint8_t p = 0; p < 4; ++p) {

        bool reached[kMaxMapNodes]{};
        bool found = false;
        bool legal = true;

        for (std::uint8_t i = 0; i < 6; ++i) {

            const std::uint8_t nodeIndex = paths[p][i];

            reached[nodeIndex] = true;

            // 当前节点允许尚未完成
            if (nodeIndex == state.currentNode) {
                found = true;
                break;
            }

            // 当前节点之前的节点必须全部完成
            if (!state.nodes[nodeIndex].cleared) {
                legal = false;
                break;
            }
        }

        if (!legal || !found) {
            continue;
        }

        // 未到达的节点不能提前完成
        for (std::uint8_t i = 0; i < state.nodeCount; ++i) {

            if (!reached[i] && state.nodes[i].cleared) {
                legal = false;
                break;
            }
        }

        if (legal) {
            return true;
        }
    }

    return false;
}
// 检查冒险状态是否合法
static bool ValidateRunState(const RunState& state) {

    // 1. 检查角色 ID
    if (state.characterId >= kCharacterCount) {
        return false;
    }

    const CharacterDef& character =
        kCharacters[state.characterId];

    // 2. 检查角色血量
    if (state.maxHp != character.maxHp ||
        state.hp < 0 ||
        state.hp > state.maxHp) {
        return false;
    }

    // 3. 检查数组容量
    if (state.deckCount < character.starterCount ||
        state.deckCount > kMaxDeck ||
        state.relicCount > kMaxRelics ||
        state.nodeCount != 8 ||
        state.nodeCount > kMaxMapNodes ||
        state.reward.count > kMaxRewardChoices) {
        return false;
    }

    // 4. 检查卡牌 ID 及角色卡池
    for (std::uint16_t i = 0; i < state.deckCount; ++i) {

        const CardId card = state.deck[i];

        if (card >= kCardCount) {
            return false;
        }

        bool found = false;

        for (std::uint8_t j = 0; j < character.poolCount; ++j) {
            if (character.pool[j] == card) {
                found = true;
                break;
            }
        }

        if (!found) {
            return false;
        }
    }

    // 5. 检查遗物 ID 和重复遗物
    for (std::uint8_t i = 0; i < state.relicCount; ++i) {

        if (state.relics[i] >= kRelicCount) {
            return false;
        }

        for (std::uint8_t j = 0; j < i; ++j) {
            if (state.relics[i] == state.relics[j]) {
                return false;
            }
        }
    }

    // 检查初始遗物是否存在
    std::uint8_t initialRelicCount = 0;

    for (std::uint16_t i = 0; i < kRelicCount; ++i) {

        if (kRelics[i].obtain != RelicObtain::Initial) {
            continue;
        }

        ++initialRelicCount;

        bool found = false;

        for (std::uint8_t j = 0; j < state.relicCount; ++j) {
            if (state.relics[j] == kRelics[i].id) {
                found = true;
                break;
            }
        }

        if (!found) {
            return false;
        }
    }

    // 6. 检查固定地图拓扑
    const std::uint8_t expectedNext[8][2] = {
        {2, kNoNode},
        {2, kNoNode},
        {3, 4},
        {5, kNoNode},
        {5, kNoNode},
        {6, kNoNode},
        {7, kNoNode},
        {kNoNode, kNoNode}
    };

    const std::uint8_t expectedNextCount[8] = {
        1, 1, 2, 1, 1, 1, 1, 0
    };

    const std::uint8_t expectedLayer[8] = {
        0, 0, 0, 1, 1, 1, 2, 2
    };

    const NodeKind expectedKind[8] = {
        NodeKind::Battle,
        NodeKind::Battle,
        NodeKind::Treasure,
        NodeKind::Battle,
        NodeKind::Battle,
        NodeKind::Treasure,
        NodeKind::Treasure,
        NodeKind::Boss
    };

    for (std::uint8_t i = 0; i < 8; ++i) {

        const MapNode& node = state.nodes[i];

        if (node.kind != static_cast<std::uint8_t>(
                             expectedKind[i]) ||
            node.layer != expectedLayer[i] ||
            node.nextCount != expectedNextCount[i]) {
            return false;
        }

        for (std::uint8_t j = 0; j < node.nextCount; ++j) {
            if (node.next[j] != expectedNext[i][j]) {
                return false;
            }
        }
    }

    // 7. 检查当前节点及地图进度
    if (state.currentNode != kNoNode &&
        state.currentNode >= state.nodeCount) {
        return false;
    }

    if (!ValidateMapProgress(state)) {
        return false;
    }

    // 8. 检查冒险结果
    if (state.outcome != RunOutcome::Ongoing &&
        state.outcome != RunOutcome::Victory &&
        state.outcome != RunOutcome::Defeat) {
        return false;
    }

    if (state.outcome == RunOutcome::Defeat) {

        if (state.hp != 0 ||
            state.currentNode == kNoNode) {
            return false;
        }

        const MapNode& node = state.nodes[state.currentNode];

        // 只能在尚未完成的战斗节点失败
        if (node.cleared ||
            node.kind == static_cast<std::uint8_t>(
                             NodeKind::Treasure)) {
            return false;
        }
    }
    else if (state.hp <= 0) {
        return false;
    }

    // 首领完成必须与冒险胜利一致
    if (state.nodes[7].cleared !=
        (state.outcome == RunOutcome::Victory)) {
        return false;
    }

    if (state.outcome == RunOutcome::Victory &&
        state.currentNode != 7) {
        return false;
    }

    // 9. 检查统计与实际完成节点数量
    std::uint16_t battlesWon = 0;
    std::uint8_t treasuresCleared = 0;

    for (std::uint8_t i = 0; i < state.nodeCount; ++i) {

        if (!state.nodes[i].cleared) {
            continue;
        }

        if (state.nodes[i].kind ==
            static_cast<std::uint8_t>(NodeKind::Treasure)) {
            ++treasuresCleared;
        }
        else {
            ++battlesWon;
        }
    }

    if (state.stats.battlesWon != battlesWon ||
        state.stats.damageDealt < 0) {
        return false;
    }

    // 10. 检查奖励状态
    if (state.reward.pending) {

        if (state.reward.count == 0 ||
            state.currentNode == kNoNode ||
            state.outcome != RunOutcome::Ongoing) {
            return false;
        }

        const MapNode& node = state.nodes[state.currentNode];

        if (!node.cleared) {
            return false;
        }

        // 卡牌奖励
        if (state.reward.kind == RewardKind::Card) {

            // 只能由普通战斗产生
            if (node.kind != static_cast<std::uint8_t>(
                                 NodeKind::Battle)) {
                return false;
            }

            for (std::uint8_t i = 0; i < state.reward.count; ++i) {

                const CardId card = state.reward.cards[i];

                if (card >= kCardCount) {
                    return false;
                }

                bool found = false;

                for (std::uint8_t j = 0;
                     j < character.poolCount; ++j) {

                    if (character.pool[j] == card) {
                        found = true;
                        break;
                    }
                }

                if (!found) {
                    return false;
                }

                // 候选卡牌不能重复
                for (std::uint8_t j = 0; j < i; ++j) {
                    if (state.reward.cards[j] == card) {
                        return false;
                    }
                }
            }
        }

        // 遗物奖励
        else if (state.reward.kind == RewardKind::Relic) {

            if (node.kind != static_cast<std::uint8_t>(
                                 NodeKind::Treasure) ||
                state.relicCount >= kMaxRelics) {
                return false;
            }

            for (std::uint8_t i = 0; i < state.reward.count; ++i) {

                const RelicId relic = state.reward.relics[i];

                if (relic >= kRelicCount ||
                    kRelics[relic].obtain != RelicObtain::Treasure) {
                    return false;
                }

                // 不允许候选包含已拥有的遗物
                for (std::uint8_t j = 0;
                     j < state.relicCount; ++j) {

                    if (state.relics[j] == relic) {
                        return false;
                    }
                }

                // 候选遗物不能重复
                for (std::uint8_t j = 0; j < i; ++j) {
                    if (state.reward.relics[j] == relic) {
                        return false;
                    }
                }
            }
        }

        else {
            return false;
        }
    }
    else if (state.reward.count != 0) {
        return false;
    }

    // 11. 检查宝箱节点及已领取遗物数量
    std::uint8_t expectedRelicCount =
        initialRelicCount + treasuresCleared;

    // 当前宝箱已完成，但是遗物尚未领取
    if (state.reward.pending &&
        state.reward.kind == RewardKind::Relic) {

        if (treasuresCleared == 0) {
            return false;
        }

        --expectedRelicCount;
    }

    if (state.relicCount != expectedRelicCount) {
        return false;
    }

    // 当前宝箱只能处于已完成状态
    if (state.currentNode != kNoNode) {

        const MapNode& current =
            state.nodes[state.currentNode];

        if (current.kind == static_cast<std::uint8_t>(
                                NodeKind::Treasure) &&
            !current.cleared) {
            return false;
        }
    }

    return true;
}
}
Adventure Adventure::Create(std::uint8_t characterId, std::uint32_t seed) {
    Adventure adventure;

    // Validate content and character ID.
    if (ValidateContent() != nullptr || characterId >= kCharacterCount) {
        return {};
    }

    RunState& state = adventure.state_;
    const CharacterDef& character = kCharacters[characterId];

    // Initialize character and starter deck.
    state.characterId = characterId;
    state.hp = character.maxHp;
    state.maxHp = character.maxHp;
    state.deckCount = character.starterCount;

    for (std::uint16_t i = 0; i < state.deckCount; ++i) {
        state.deck[i] = character.starterDeck[i];
    }

    // Shuffle the starter deck using Fisher-Yates.
    // 初始化随机数生成器
Rng rng{seed};

// Fisher-Yates：从后往前打乱初始牌组
for (std::uint16_t i = state.deckCount; i > 1; --i) {
    const std::uint16_t j =
        static_cast<std::uint16_t>(rng.Range(i));

    const CardId temp = state.deck[i - 1];
    state.deck[i - 1] = state.deck[j];
    state.deck[j] = temp;
}

// 保存洗牌后的随机状态
state.rngState = rng.state;

    // Initialize relics from the content table.
    for (std::uint16_t i = 0; i < kRelicCount; ++i) {
        if (kRelics[i].obtain == RelicObtain::Initial) {
            if (state.relicCount >= kMaxRelics) {
                return {};
            }
            state.relics[state.relicCount++] = kRelics[i].id;
        }
    }

    // Initialize the fixed chapter map.
    state.nodeCount = 8;

    const auto battle = static_cast<std::uint8_t>(NodeKind::Battle);
    const auto treasure = static_cast<std::uint8_t>(NodeKind::Treasure);
    const auto boss = static_cast<std::uint8_t>(NodeKind::Boss);

    state.nodes[0] = {battle,   0, {2, kNoNode}, 1, false};
    state.nodes[1] = {battle,   0, {2, kNoNode}, 1, false};
    state.nodes[2] = {treasure, 0, {3, 4},       2, false};
    state.nodes[3] = {battle,   1, {5, kNoNode}, 1, false};
    state.nodes[4] = {battle,   1, {5, kNoNode}, 1, false};
    state.nodes[5] = {treasure, 1, {6, kNoNode}, 1, false};
    state.nodes[6] = {treasure, 2, {7, kNoNode}, 1, false};
    state.nodes[7] = {boss,     2, {kNoNode, kNoNode}, 0, false};

    // Finish run initialization.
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
        reachable = (nodeIndex == 0 || nodeIndex == 1);
    }
    else {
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

    // 进入宝箱节点时生成遗物候选
    if (node.kind == static_cast<std::uint8_t>(NodeKind::Treasure)) {

        RewardChoice reward{};
        reward.kind = RewardKind::Relic;

        // 按遗物 ID 顺序遍历内容表
        for (std::uint16_t i = 0; i < kRelicCount; ++i) {

            if (reward.count >= kMaxRewardChoices) {
                break;
            }

            // 只允许宝箱来源的遗物
            if (kRelics[i].obtain != RelicObtain::Treasure) {
                continue;
            }

            // 检查玩家是否已经拥有该遗物
            bool owned = false;

            for (std::uint8_t j = 0; j < state_.relicCount; ++j) {
                if (state_.relics[j] == kRelics[i].id) {
                    owned = true;
                    break;
                }
            }

            // 未拥有的遗物加入候选
            if (!owned) {
                reward.relics[reward.count++] = kRelics[i].id;
            }
        }

        // 宝箱没有可选遗物时视为状态异常
        if (reward.count == 0) {
            return {RunCode::InternalError};
        }

        reward.pending = true;
        state_.reward = reward;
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

    // 根据当前节点确定敌人 ID
    std::uint16_t enemyId = 0;

    if (state_.currentNode == 0 || state_.currentNode == 1) {
        enemyId = 0;
    }
    else if (state_.currentNode == 3 || state_.currentNode == 4) {
        enemyId = 1;
    }
    else if (state_.currentNode == 7) {
        enemyId = 2;
    }
    else {
        return {};
    }

    // 检查敌人和玩家数据是否合法
    if (enemyId >= kEnemyCount ||
        state_.hp <= 0 ||
        state_.hp > state_.maxHp ||
        state_.deckCount > kMaxDeck ||
        state_.relicCount > kMaxRelics) {
        return {};
    }

    // 单机冒险每场只有一个玩家和一个敌人
    config.playerCount = 1;
    config.enemyCount = 1;
    config.enemyIds[0] = enemyId;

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

    if (config.enemyCount != 1 ||
        final.playerCount != 1 ||
        final.enemyCount != 1 ||
        final.actorCount != 2) {
        return {RunCode::InternalError};
    }

    const ActorState& player = final.actors[kPlayerActorBase];
    const ActorState& enemy = final.actors[kEnemyActorBase];

    // 检查角色身份、敌人身份及血量
    if (player.kind != ActorKind::Player ||
        enemy.kind != ActorKind::Enemy ||
        player.characterId != state_.characterId ||
        enemy.enemyId != config.enemyIds[0] ||
        player.maxHp != state_.maxHp ||
        player.hp < 0 ||
        player.hp > state_.maxHp) {
        return {RunCode::InternalError};
    }

    // 检查血量与战斗结果是否一致
    if (final.outcome == Outcome::Victory &&
        (player.hp <= 0 || enemy.hp != 0)) {
        return {RunCode::InternalError};
    }

    if (final.outcome == Outcome::Defeat && player.hp != 0) {
        return {RunCode::InternalError};
    }

    // 生成临时奖励，避免失败时修改冒险状态
    RewardChoice reward{};
    Rng rng{final.rngState};

    // 普通战斗胜利且牌组未满时生成卡牌奖励
    if (final.outcome == Outcome::Victory &&
        node.kind == static_cast<std::uint8_t>(NodeKind::Battle) &&
        state_.deckCount < kMaxDeck) {

        const CharacterDef& character =
            kCharacters[state_.characterId];

        if (character.poolCount == 0 ||
            character.poolCount > kMaxPoolCards) {
            return {RunCode::InternalError};
        }

        // 复制角色卡池
        CardId pool[kMaxPoolCards]{};

        for (std::uint8_t i = 0; i < character.poolCount; ++i) {
            pool[i] = character.pool[i];
        }

        // Fisher-Yates：从后往前洗牌
        for (std::uint8_t i = character.poolCount; i > 1; --i) {
            const std::uint8_t j =
                static_cast<std::uint8_t>(rng.Range(i));

            const CardId temp = pool[i - 1];
            pool[i - 1] = pool[j];
            pool[j] = temp;
        }

        // 从洗牌后的卡池取前 3 张
        reward.kind = RewardKind::Card;

        for (std::uint8_t i = 0;
             i < character.poolCount && i < kMaxRewardChoices;
             ++i) {
            reward.cards[reward.count++] = pool[i];
        }

        reward.pending = true;
    }

    // 回写血量、随机状态及奖励
    state_.hp = player.hp;
    state_.rngState = rng.state;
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

    // 检查候选数量是否合法
    if (state_.reward.count == 0 ||
        state_.reward.count > kMaxRewardChoices) {
        return {RunCode::InternalError};
    }

    // 检查奖励下标
    if (index >= state_.reward.count) {
        return {RunCode::IndexOutOfRange};
    }

    // 领取卡牌奖励
    if (state_.reward.kind == RewardKind::Card) {

        const CardId card = state_.reward.cards[index];

        // 检查卡牌 ID 和牌组容量
        if (card >= kCardCount ||
            state_.deckCount > kMaxDeck) {
            return {RunCode::InternalError};
        }

        // 牌组未满时追加卡牌
        if (state_.deckCount < kMaxDeck) {
            state_.deck[state_.deckCount++] = card;
        }
    }

    // 领取遗物奖励
    else if (state_.reward.kind == RewardKind::Relic) {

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
    }

    else {
        return {RunCode::InternalError};
    }

    // 清除已经领取的奖励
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
