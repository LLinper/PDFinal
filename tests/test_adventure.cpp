#include "TestRunner.h"
#include "core/Core.h"
#include "core/Content.h"
#include "../core/src/AdventureInternal.h"

#include <algorithm>

using namespace core;

// 用 World 创建初始战局，再构造指定战果，单独验证冒险结算。
static bool MakeFinalBattleState(
    const Adventure& adventure,
    Outcome outcome,
    std::int16_t hp,
    BattleState& final) {
    World world = World::Create(
        adventure.MakeBattleConfig(),
        adventure.State().rngState);

    CHECK(world.IsValid());

    if (!world.IsValid()) {
        return false;
    }

    final = world.State();

    final.phase = Phase::BattleOver;
    final.outcome = outcome;
    final.round = 3;

    final.actors[kPlayerActorBase].hp = hp;

    if (outcome == Outcome::Victory) {
        final.actors[kEnemyActorBase].hp = 0;
    }

    return true;
}

void Test_Adventure_SnapshotIgnoresSlots() {
    Adventure adventure = Adventure::Create(0, 12345);

    CHECK(adventure.IsValid());
    if (!adventure.IsValid()) {
        return;
    }

    RunSnapshot snapshot = adventure.Save();

    CHECK(snapshot.state.deckCount < kMaxDeck);
    CHECK(snapshot.state.nodeCount < kMaxMapNodes);

    if (snapshot.state.deckCount >= kMaxDeck ||
        snapshot.state.nodeCount >= kMaxMapNodes) {
        return;
    }

    // 修改牌组的无效槽位
    snapshot.state.deck[snapshot.state.deckCount] = 65535;

    // 修改地图的无效槽位
    snapshot.state.nodes[snapshot.state.nodeCount].kind = 255;

    // 修改未启用的奖励数组
    snapshot.state.reward.cards[0] = 65535;

    Adventure restored;

    const bool loaded = restored.Load(snapshot);

    // 修改无效槽位不应影响快照加载
    CHECK(loaded);

    if (loaded) {
        CHECK(restored.IsValid());
        CHECK(restored.Save().checksum == snapshot.checksum);
    }
}

void Test_Adventure_SnapshotReject() {
    Adventure adventure = Adventure::Create(0, 12345);

    CHECK(adventure.IsValid());
    if (!adventure.IsValid()) {
        return;
    }

    const RunSnapshot before = adventure.Save();

    // 测试非法版本
    RunSnapshot bad = before;
    ++bad.version;

    CHECK(!adventure.Load(bad));
    CHECK(adventure.Save().checksum == before.checksum);

    // 测试非法校验和
    bad = before;
    bad.checksum ^= 1u;

    CHECK(!adventure.Load(bad));
    CHECK(adventure.Save().checksum == before.checksum);

    // 以下只破坏状态语义，保留正确的版本和校验和。
    // 测试非法角色 ID
    bad = before;
    bad.state.characterId = 255;
    bad.checksum = core::RunChecksum(bad.state);

    CHECK(!adventure.Load(bad));
    CHECK(adventure.Save().checksum == before.checksum);

    // 测试牌组容量越界
    bad = before;
    bad.state.deckCount = kMaxDeck + 1;
    bad.checksum = core::RunChecksum(bad.state);

    CHECK(!adventure.Load(bad));
    CHECK(adventure.Save().checksum == before.checksum);

    // 测试遗物容量越界
    bad = before;
    bad.state.relicCount = kMaxRelics + 1;
    bad.checksum = core::RunChecksum(bad.state);

    CHECK(!adventure.Load(bad));
    CHECK(adventure.Save().checksum == before.checksum);

    // 测试地图容量越界
    bad = before;
    bad.state.nodeCount = kMaxMapNodes + 1;
    bad.checksum = core::RunChecksum(bad.state);

    CHECK(!adventure.Load(bad));
    CHECK(adventure.Save().checksum == before.checksum);

    // 测试后继数量越界
    bad = before;
    bad.state.nodes[0].nextCount = 3;
    bad.checksum = core::RunChecksum(bad.state);

    CHECK(!adventure.Load(bad));
    CHECK(adventure.Save().checksum == before.checksum);

    // 测试非法卡牌 ID
    bad = before;
    bad.state.deck[0] = kCardCount;
    bad.checksum = core::RunChecksum(bad.state);

    CHECK(!adventure.Load(bad));
    CHECK(adventure.Save().checksum == before.checksum);

    // 测试非法地图连接
    bad = before;
    bad.state.nodes[0].next[0] = 255;
    bad.checksum = core::RunChecksum(bad.state);

    CHECK(!adventure.Load(bad));
    CHECK(adventure.Save().checksum == before.checksum);

    // 测试非法奖励数量
    bad = before;
    bad.state.reward.count = kMaxRewardChoices + 1;
    bad.checksum = core::RunChecksum(bad.state);

    CHECK(!adventure.Load(bad));
    CHECK(adventure.Save().checksum == before.checksum);

    // 血量不能为负
    bad = before;
    bad.state.hp = -1;
    bad.checksum = core::RunChecksum(bad.state);

    CHECK(!adventure.Load(bad));
    CHECK(adventure.Save().checksum == before.checksum);

    // 非法遗物 ID
    bad = before;
    bad.state.relics[0] = kRelicCount;
    bad.checksum = core::RunChecksum(bad.state);

    CHECK(!adventure.Load(bad));
    CHECK(adventure.Save().checksum == before.checksum);

    // 后继下标虽然有效，但不符合固定拓扑
    bad = before;
    bad.state.nodes[0].next[0] = 7;
    bad.checksum = core::RunChecksum(bad.state);

    CHECK(!adventure.Load(bad));
    CHECK(adventure.Save().checksum == before.checksum);

    // 当前节点本身合法，但不能跳过前置节点直接进入第二层战斗
    bad = before;
    bad.state.currentNode = 3;
    bad.checksum = core::RunChecksum(bad.state);

    CHECK(!adventure.Load(bad));
    CHECK(adventure.Save().checksum == before.checksum);

    // 首领尚未击败，不能标为胜利
    bad = before;
    bad.state.outcome = RunOutcome::Victory;
    bad.checksum = core::RunChecksum(bad.state);

    CHECK(!adventure.Load(bad));
    CHECK(adventure.Save().checksum == before.checksum);

    // 胜场数必须与已完成的战斗一致
    bad = before;
    bad.state.stats.battlesWon = 1;
    bad.checksum = core::RunChecksum(bad.state);

    CHECK(!adventure.Load(bad));
    CHECK(adventure.Save().checksum == before.checksum);

    // 尚未打开宝箱，不能持有宝箱遗物
    bad = before;
    bad.state.relics[1] = 1;
    bad.state.relicCount = 2;
    bad.checksum = core::RunChecksum(bad.state);

    CHECK(!adventure.Load(bad));
    CHECK(adventure.Save().checksum == before.checksum);

    // 多次非法加载后原冒险状态仍然有效
    CHECK(adventure.IsValid());
    CHECK(adventure.State().currentNode == kNoNode);
    CHECK(adventure.Save().checksum == before.checksum);
}

void Test_Adventure_SnapshotInvalidSource() {
    // 测试无效 Adventure 的快照
    Adventure invalid;
    Adventure restored;

    CHECK(!restored.Load(invalid.Save()));
    CHECK(!restored.IsValid());
}

void Test_Adventure_SnapshotReward() {
    Adventure original = Adventure::Create(0, 12345);

    CHECK(original.IsValid());
    if (!original.IsValid()) {
        return;
    }

    CHECK(original.EnterNode(0).code == RunCode::Ok);

    // 构造普通战斗胜利结果
    BattleState final{};

    if (!MakeFinalBattleState(
            original, Outcome::Victory, 30, final)) {
        return;
    }

    CHECK(original.ApplyBattleResult(final).code == RunCode::Ok);
    CHECK(original.State().reward.pending);

    // 在奖励尚未领取时保存快照
    RunSnapshot snapshot = original.Save();

    // 待选时，候选数量和候选内容都参与校验和。
    Adventure target = original;
    RunSnapshot bad = snapshot;
    bad.state.reward.count = kMaxRewardChoices + 1;
    bad.checksum = core::RunChecksum(bad.state);
    CHECK(!target.Load(bad));
    CHECK(target.Save().checksum == snapshot.checksum);

    target = original;
    bad = snapshot;
    bad.state.reward.cards[1] = bad.state.reward.cards[0];
    bad.checksum = core::RunChecksum(bad.state);
    CHECK(!target.Load(bad));
    CHECK(target.Save().checksum == snapshot.checksum);

    Adventure restored;

    const bool loaded = restored.Load(snapshot);

    CHECK(loaded);
    if (!loaded) {
        return;
    }

    // 检查恢复后的冒险状态
    CHECK(restored.State().hp == 30);
    CHECK(restored.State().currentNode == 0);
    CHECK(restored.State().nodes[0].cleared);

    // 检查奖励状态
    CHECK(restored.State().reward.pending);
    CHECK(restored.State().reward.kind == RewardKind::Card);
    CHECK(restored.State().reward.count == 3);

    // 检查随机状态
    CHECK(restored.State().rngState ==
          original.State().rngState);

    // 检查卡牌候选
    for (std::uint8_t i = 0; i < 3; ++i) {
        CHECK(restored.State().reward.cards[i] ==
              original.State().reward.cards[i]);
    }

    // 恢复后仍然不能跳过奖励
    CHECK(restored.EnterNode(2).code == RunCode::NotPending);

    // 原对象和恢复对象执行相同操作
    CHECK(original.ChooseReward(1).code == RunCode::Ok);
    CHECK(restored.ChooseReward(1).code == RunCode::Ok);

    CHECK(original.EnterNode(2).code == RunCode::Ok);
    CHECK(restored.EnterNode(2).code == RunCode::Ok);

    CHECK(original.ChooseReward(0).code == RunCode::Ok);
    CHECK(restored.ChooseReward(0).code == RunCode::Ok);

    // 检查恢复后继续发展的确定性
    CHECK(original.Save().checksum ==
          restored.Save().checksum);
}

void Test_Adventure_SnapshotRoundtrip() {
    Adventure original = Adventure::Create(0, 12345);

    CHECK(original.IsValid());
    if (!original.IsValid()) {
        return;
    }

    // 保存冒险快照
    RunSnapshot snapshot = original.Save();

    CHECK(snapshot.version == kSnapshotVersion);

    // 创建默认无效的冒险对象
    Adventure restored;

    CHECK(!restored.IsValid());

    // 加载快照
    const bool loaded = restored.Load(snapshot);

    CHECK(loaded);
    if (!loaded) {
        return;
    }

    CHECK(restored.IsValid());

    const RunState& a = original.State();
    const RunState& b = restored.State();

    // 检查角色属性
    CHECK(a.characterId == b.characterId);
    CHECK(a.hp == b.hp);
    CHECK(a.maxHp == b.maxHp);

    // 检查牌组和遗物数量
    CHECK(a.deckCount == b.deckCount);
    CHECK(a.relicCount == b.relicCount);

    // 检查牌组内容
    for (std::uint16_t i = 0; i < a.deckCount; ++i) {
        CHECK(a.deck[i] == b.deck[i]);
    }

    // 检查遗物内容
    for (std::uint8_t i = 0; i < a.relicCount; ++i) {
        CHECK(a.relics[i] == b.relics[i]);
    }

    // 检查冒险进度及随机状态
    CHECK(a.currentNode == b.currentNode);
    CHECK(a.nodeCount == b.nodeCount);
    CHECK(a.outcome == b.outcome);
    CHECK(a.rngState == b.rngState);

    // 恢复后再次保存，校验和应一致
    CHECK(restored.Save().checksum == snapshot.checksum);
}

void Test_Adventure_FullChapter() {
    // 使用两个角色及不同地图分支进行测试
    for (std::uint8_t id = 0; id < 2; ++id) {
        Adventure adventure = Adventure::Create(id, 12345);

        CHECK(adventure.IsValid());
        if (!adventure.IsValid()) {
            continue;
        }

        const std::uint16_t starterCount =
            adventure.State().deckCount;

        // 两条不同的完整章节路径
        const std::uint8_t path[6] = {
            id,
            2,
            static_cast<std::uint8_t>(3 + id),
            5,
            6,
            7
        };

        std::uint8_t treasureCount = 0;
        std::uint8_t battleCount = 0;
        bool completed = true;

        for (std::uint8_t i = 0; i < 6; ++i) {
            const RunResult enter =
                adventure.EnterNode(path[i]);

            CHECK(enter.code == RunCode::Ok);

            if (enter.code != RunCode::Ok) {
                completed = false;
                break;
            }

            const RunState& state = adventure.State();
            const MapNode& node = state.nodes[path[i]];

            // 宝箱节点
            if (node.kind ==
                static_cast<std::uint8_t>(NodeKind::Treasure)) {
                CHECK(state.reward.pending);
                CHECK(state.reward.kind == RewardKind::Relic);

                // 三个宝箱依次提供 3、2、1 件遗物
                CHECK(state.reward.count == 3 - treasureCount);

                // 最后一件遗物也需要主动选择
                const RunResult choose = adventure.ChooseReward(0);

                CHECK(choose.code == RunCode::Ok);

                if (choose.code != RunCode::Ok) {
                    completed = false;
                    break;
                }

                ++treasureCount;
                CHECK(state.relicCount == 1 + treasureCount);
            } else {
                // 普通战斗或首领战
                BattleConfig config =
                    adventure.MakeBattleConfig();

                CHECK(config.enemyCount == 1);
                CHECK(config.enemyIds[0] == battleCount);

                BattleState final{};

                if (!MakeFinalBattleState(
                        adventure, Outcome::Victory, 30, final)) {
                    completed = false;
                    break;
                }

                const RunResult apply =
                    adventure.ApplyBattleResult(final);

                CHECK(apply.code == RunCode::Ok);

                if (apply.code != RunCode::Ok) {
                    completed = false;
                    break;
                }

                ++battleCount;

                // 普通战斗胜利后领取卡牌
                if (node.kind ==
                    static_cast<std::uint8_t>(NodeKind::Battle)) {
                    CHECK(state.reward.pending);
                    CHECK(state.reward.kind == RewardKind::Card);

                    const RunResult choose =
                        adventure.ChooseReward(0);

                    CHECK(choose.code == RunCode::Ok);

                    if (choose.code != RunCode::Ok) {
                        completed = false;
                        break;
                    }
                } else {
                    // 首领胜利后不再发奖励
                    CHECK(!state.reward.pending);
                    CHECK(state.reward.count == 0);
                    CHECK(state.outcome == RunOutcome::Victory);
                }
            }
        }

        CHECK(completed);
        if (!completed) {
            continue;
        }

        const RunState& state = adventure.State();

        // 检查最终冒险结果
        CHECK(state.outcome == RunOutcome::Victory);
        CHECK(state.currentNode == 7);
        CHECK(state.hp == 30);

        // 三次战斗和三个宝箱
        CHECK(battleCount == 3);
        CHECK(treasureCount == 3);

        // 两次卡牌奖励、三次遗物奖励
        CHECK(state.deckCount == starterCount + 2);
        CHECK(state.relicCount == 4);

        // 检查最终统计
        CHECK(state.stats.battlesWon == 3);
        CHECK(state.stats.roundsPlayed == 9);

        // 检查遗物没有重复
        for (std::uint8_t i = 0; i < state.relicCount; ++i) {
            for (std::uint8_t j = i + 1;
                 j < state.relicCount; ++j) {
                CHECK(state.relics[i] != state.relics[j]);
            }
        }

        // 检查实际经过的所有节点均已完成
        for (std::uint8_t i = 0; i < 6; ++i) {
            CHECK(state.nodes[path[i]].cleared);
        }

        // 通关后禁止继续操作
        CHECK(adventure.EnterNode(0).code == RunCode::RunOver);
        CHECK(adventure.ChooseReward(0).code == RunCode::RunOver);
    }
}

void Test_Adventure_ChooseRelic() {
    Adventure adventure = Adventure::Create(0, 12345);

    CHECK(adventure.IsValid());
    if (!adventure.IsValid()) {
        return;
    }

    CHECK(adventure.EnterNode(0).code == RunCode::Ok);

    BattleState final{};

    if (!MakeFinalBattleState(
            adventure, Outcome::Victory, 30, final)) {
        return;
    }

    CHECK(adventure.ApplyBattleResult(final).code == RunCode::Ok);
    CHECK(adventure.ChooseReward(0).code == RunCode::Ok);

    const std::uint32_t oldRngState =
        adventure.State().rngState;

    // 进入第一个宝箱
    const RunResult result = adventure.EnterNode(2);

    CHECK(result.code == RunCode::Ok);
    if (result.code != RunCode::Ok) {
        return;
    }

    const RunState& state = adventure.State();

    CHECK(state.currentNode == 2);
    CHECK(state.nodes[2].cleared);

    // 检查宝箱奖励
    CHECK(state.reward.pending);
    CHECK(state.reward.kind == RewardKind::Relic);
    CHECK(state.reward.count == 3);

    CHECK(state.reward.relics[0] == 1);
    CHECK(state.reward.relics[1] == 2);
    CHECK(state.reward.relics[2] == 3);

    // 宝箱不消耗随机数，也不产生战斗
    CHECK(state.rngState == oldRngState);
    CHECK(adventure.MakeBattleConfig().enemyCount == 0);

    // 未领取奖励不能进入下一节点
    CHECK(adventure.EnterNode(3).code == RunCode::NotPending);

    const std::uint8_t oldRelicCount = state.relicCount;
    const RelicId selectedRelic = state.reward.relics[1];

    // 非法奖励下标
    CHECK(adventure.ChooseReward(3).code ==
          RunCode::IndexOutOfRange);

    CHECK(state.relicCount == oldRelicCount);
    CHECK(state.reward.pending);

    // 领取遗物
    CHECK(adventure.ChooseReward(1).code == RunCode::Ok);

    CHECK(state.relicCount == oldRelicCount + 1);
    CHECK(state.relics[oldRelicCount] == selectedRelic);
    CHECK(!state.reward.pending);
    CHECK(state.reward.count == 0);
    CHECK(state.rngState == oldRngState);

    // 不能重复领取
    CHECK(adventure.ChooseReward(1).code == RunCode::NotPending);

    // 不允许跳过第二场战斗
    CHECK(adventure.EnterNode(5).code == RunCode::NodeNotReachable);

    // 进入第二场战斗
    CHECK(adventure.EnterNode(3).code == RunCode::Ok);

    BattleConfig config = adventure.MakeBattleConfig();

    // 检查跨战斗继承
    CHECK(config.enemyCount == 1);
    CHECK(config.enemyIds[0] == 1);
    CHECK(config.players[0].hp == 30);
    CHECK(config.players[0].deckCount == state.deckCount);
    CHECK(config.players[0].relicCount == state.relicCount);
    CHECK(config.players[0].relics[oldRelicCount] == selectedRelic);
}

void Test_Adventure_ChooseCard() {
    Adventure adventure = Adventure::Create(0, 12345);

    CHECK(adventure.IsValid());
    if (!adventure.IsValid()) {
        return;
    }

    // 没有奖励时不能领取
    CHECK(adventure.ChooseReward(0).code == RunCode::NotPending);

    CHECK(adventure.EnterNode(0).code == RunCode::Ok);

    BattleState final{};

    if (!MakeFinalBattleState(
            adventure, Outcome::Victory, 30, final)) {
        return;
    }

    const RunResult result =
        adventure.ApplyBattleResult(final);

    CHECK(result.code == RunCode::Ok);
    if (result.code != RunCode::Ok) {
        return;
    }

    const RunState& state = adventure.State();

    CHECK(state.reward.pending);
    CHECK(state.reward.kind == RewardKind::Card);
    CHECK(state.reward.count == 3);

    const std::uint16_t oldDeckCount = state.deckCount;
    const std::uint32_t oldRngState = state.rngState;
    const CardId selectedCard = state.reward.cards[1];

    // 测试非法奖励下标
    CHECK(adventure.ChooseReward(3).code ==
          RunCode::IndexOutOfRange);

    CHECK(state.reward.pending);
    CHECK(state.deckCount == oldDeckCount);

    // 领取第二张候选卡牌
    CHECK(adventure.ChooseReward(1).code == RunCode::Ok);

    CHECK(state.deckCount == oldDeckCount + 1);
    CHECK(state.deck[oldDeckCount] == selectedCard);

    // 检查奖励状态清除
    CHECK(!state.reward.pending);
    CHECK(state.reward.count == 0);

    // 领取奖励不消耗随机数
    CHECK(state.rngState == oldRngState);

    // 禁止重复领取
    CHECK(adventure.ChooseReward(1).code == RunCode::NotPending);

    // 领取奖励后允许进入宝箱
    CHECK(adventure.EnterNode(2).code == RunCode::Ok);
}

// §6.3、§9 第 6 条：只有未满的牌组才发奖励、消耗随机数。
static void CheckDeckLimit(const Adventure& entered, std::uint16_t count) {
    RunSnapshot snapshot = entered.Save();
    CHECK(count <= kMaxDeck && snapshot.state.deckCount <= count);
    if (count > kMaxDeck || snapshot.state.deckCount > count) {
        return;
    }
    while (snapshot.state.deckCount < count) {
        snapshot.state.deck[snapshot.state.deckCount++] = snapshot.state.deck[0];
    }
    snapshot.checksum = core::RunChecksum(snapshot.state);

    Adventure adventure;
    const bool loaded = adventure.Load(snapshot);
    CHECK(loaded);
    if (!loaded) {
        return;
    }

    BattleState final{};
    if (!MakeFinalBattleState(adventure, Outcome::Victory, 30, final)) {
        return;
    }

    CHECK(adventure.ApplyBattleResult(final).code == RunCode::Ok);
    const RunState& state = adventure.State();
    if (count == kMaxDeck) {
        CHECK(!state.reward.pending);
        CHECK(state.reward.count == 0);
        CHECK(state.rngState == final.rngState);
    } else {
        CHECK(state.reward.pending);
        CHECK(state.reward.count == 3);
        CHECK(state.rngState != final.rngState);
        CHECK(adventure.ChooseReward(0).code == RunCode::Ok);
    }
    CHECK(state.deckCount == kMaxDeck);
    CHECK(adventure.EnterNode(2).code == RunCode::Ok);
}

void Test_Adventure_RewardDeterministic() {
    Adventure a = Adventure::Create(0, 12345);
    Adventure b = Adventure::Create(0, 12345);

    CHECK(a.IsValid());
    CHECK(b.IsValid());

    if (!a.IsValid() || !b.IsValid()) {
        return;
    }

    CHECK(a.EnterNode(0).code == RunCode::Ok);
    CHECK(b.EnterNode(0).code == RunCode::Ok);

    BattleState final{};

    if (!MakeFinalBattleState(
            a, Outcome::Victory, 30, final)) {
        return;
    }

    CheckDeckLimit(a, kMaxDeck - 1);
    CheckDeckLimit(a, kMaxDeck);

    // 在同一战前状态上只改变战斗结束时的随机态。
    Adventure first = a;
    Adventure second = a;
    BattleState changed = final;
    changed.rngState = 1u;
    CHECK(first.ApplyBattleResult(changed).code == RunCode::Ok);
    changed.rngState = 2u;
    CHECK(second.ApplyBattleResult(changed).code == RunCode::Ok);

    // §9 第 6 条：对 8 张卡池做逆向 Fisher–Yates，核对前 3 张及最终随机态。
    const CardId* pool = kCharacters[0].pool;
    const CardId expectedFirst[] = {pool[2], pool[4], pool[5]};
    const CardId expectedSecond[] = {pool[0], pool[6], pool[1]};
    const RewardChoice& r1 = first.State().reward;
    const RewardChoice& r2 = second.State().reward;
    CHECK(r1.pending && r1.count == 3);
    CHECK(r2.pending && r2.count == 3);
    CHECK(!std::equal(r1.cards, r1.cards + 3, r2.cards));
    CHECK(std::equal(r1.cards, r1.cards + 3, expectedFirst));
    CHECK(std::equal(r2.cards, r2.cards + 3, expectedSecond));
    CHECK(first.State().rngState == 0x25B2331Au);
    CHECK(second.State().rngState == 0xE8358359u);

    // 相同战果应推进随机流，且能复现同一组候选。
    const std::uint32_t before = final.rngState;
    CHECK(a.ApplyBattleResult(final).code == RunCode::Ok);
    CHECK(b.ApplyBattleResult(final).code == RunCode::Ok);
    CHECK(a.State().rngState != before);

    CHECK(a.State().rngState == b.State().rngState);
    CHECK(a.State().reward.count == 3);
    CHECK(b.State().reward.count == 3);

    for (std::uint8_t i = 0; i < 3; ++i) {
        CHECK(a.State().reward.cards[i] ==
              b.State().reward.cards[i]);
    }
}

void Test_Adventure_InvalidBattleResult() {
    Adventure adventure = Adventure::Create(0, 12345);

    CHECK(adventure.IsValid());
    if (!adventure.IsValid()) {
        return;
    }

    BattleState final{};

    // 尚未进入节点时不能结算
    CHECK(adventure.ApplyBattleResult(final).code ==
          RunCode::NotPending);

    CHECK(adventure.EnterNode(0).code == RunCode::Ok);

    // 构造尚未结束的战斗
    World world = World::Create(
        adventure.MakeBattleConfig(),
        adventure.State().rngState);

    CHECK(world.IsValid());
    if (!world.IsValid()) {
        return;
    }

    const RunState before = adventure.State();

    CHECK(adventure.ApplyBattleResult(world.State()).code ==
          RunCode::NotPending);

    // 构造错误角色身份的战果
    if (!MakeFinalBattleState(
            adventure, Outcome::Victory, 30, final)) {
        return;
    }

    final.actors[kPlayerActorBase].characterId = 255;

    CHECK(adventure.ApplyBattleResult(final).code ==
          RunCode::InternalError);

    // 检查拒绝操作后关键状态不变
    const RunState& after = adventure.State();

    CHECK(after.hp == before.hp);
    CHECK(after.currentNode == before.currentNode);
    CHECK(after.rngState == before.rngState);
    CHECK(after.stats.battlesWon == before.stats.battlesWon);
    CHECK(after.stats.roundsPlayed == before.stats.roundsPlayed);
    CHECK(after.reward.pending == before.reward.pending);
    CHECK(after.nodes[0].cleared == before.nodes[0].cleared);
    CHECK(after.outcome == before.outcome);
}

void Test_Adventure_BattleDefeat() {
    Adventure adventure = Adventure::Create(1, 12345);

    CHECK(adventure.IsValid());
    if (!adventure.IsValid()) {
        return;
    }

    CHECK(adventure.EnterNode(1).code == RunCode::Ok);

    BattleState final{};

    if (!MakeFinalBattleState(
            adventure, Outcome::Defeat, 0, final)) {
        return;
    }

    CHECK(adventure.ApplyBattleResult(final).code == RunCode::Ok);

    const RunState& state = adventure.State();

    // 检查冒险失败状态
    CHECK(state.hp == 0);
    CHECK(state.outcome == RunOutcome::Defeat);
    CHECK(state.stats.battlesWon == 0);
    CHECK(state.stats.roundsPlayed == 3);
    CHECK(state.rngState == final.rngState);

    // 战斗失败不发奖励
    CHECK(!state.reward.pending);
    CHECK(state.reward.count == 0);

    // 冒险结束后不能继续进入节点或结算
    CHECK(adventure.EnterNode(2).code == RunCode::RunOver);
    CHECK(adventure.ApplyBattleResult(final).code == RunCode::RunOver);

    CHECK(adventure.MakeBattleConfig().enemyCount == 0);
}

void Test_Adventure_BattleVictory() {
    Adventure adventure = Adventure::Create(0, 12345);

    CHECK(adventure.IsValid());
    if (!adventure.IsValid()) {
        return;
    }

    CHECK(adventure.EnterNode(0).code == RunCode::Ok);

    const std::uint16_t oldDeckCount =
        adventure.State().deckCount;

    const std::uint8_t oldRelicCount =
        adventure.State().relicCount;

    BattleState final{};

    if (!MakeFinalBattleState(
            adventure, Outcome::Victory, 30, final)) {
        return;
    }

    // 应用战斗结果
    CHECK(adventure.ApplyBattleResult(final).code == RunCode::Ok);

    const RunState& state = adventure.State();

    // 检查血量及跨战斗数据
    CHECK(state.hp == 30);
    CHECK(state.deckCount == oldDeckCount);
    CHECK(state.relicCount == oldRelicCount);

    // 检查统计及节点状态
    CHECK(state.stats.battlesWon == 1);
    CHECK(state.stats.roundsPlayed == 3);
    CHECK(state.currentNode == 0);
    CHECK(state.nodes[0].cleared);
    CHECK(state.outcome == RunOutcome::Ongoing);

    // 检查卡牌奖励
    CHECK(state.reward.pending);
    CHECK(state.reward.kind == RewardKind::Card);
    CHECK(state.reward.count == 3);

    // 检查奖励候选互不相同
    CHECK(state.reward.cards[0] != state.reward.cards[1]);
    CHECK(state.reward.cards[0] != state.reward.cards[2]);
    CHECK(state.reward.cards[1] != state.reward.cards[2]);

    // 检查候选来自当前角色卡池
    const CharacterDef& character = kCharacters[state.characterId];

    for (std::uint8_t i = 0; i < 3; ++i) {
        bool found = false;

        for (std::uint8_t j = 0; j < character.poolCount; ++j) {
            if (state.reward.cards[i] == character.pool[j]) {
                found = true;
                break;
            }
        }

        CHECK(found);
    }

    // 奖励未领取时不能进入下一节点
    CHECK(adventure.EnterNode(2).code == RunCode::NotPending);

    // 不能重复结算同一场战斗
    CHECK(adventure.ApplyBattleResult(final).code ==
          RunCode::NotPending);

    CHECK(state.stats.battlesWon == 1);
    CHECK(state.stats.roundsPlayed == 3);
}

// 测试战斗配置生成
void Test_Adventure_MakeBattleConfig() {
    // 测试无效冒险对象
    Adventure invalid;

    CHECK(invalid.MakeBattleConfig().enemyCount == 0);

    // 测试两个角色和两个初始战斗节点
    for (std::uint8_t id = 0; id < 2; ++id) {
        Adventure adventure = Adventure::Create(id, 12345);

        CHECK(adventure.IsValid());
        if (!adventure.IsValid()) {
            continue;
        }

        // 尚未进入节点时不能生成战斗配置
        CHECK(adventure.MakeBattleConfig().enemyCount == 0);

        // 进入对应的初始战斗节点
        const RunResult result = adventure.EnterNode(id);

        CHECK(result.code == RunCode::Ok);
        if (result.code != RunCode::Ok) {
            continue;
        }

        const RunState& state = adventure.State();
        const std::uint32_t oldRngState = state.rngState;
        const std::uint8_t oldNode = state.currentNode;

        // 生成战斗配置
        BattleConfig config = adventure.MakeBattleConfig();

        // 检查玩家和敌人数量
        CHECK(config.playerCount == 1);
        CHECK(config.enemyCount == 1);

        // 两个初始节点的敌人均为 ID 0
        CHECK(config.enemyIds[0] == 0);

        const PlayerSetup& player = config.players[0];

        // 检查角色和血量
        CHECK(player.characterId == state.characterId);
        CHECK(player.hp == state.hp);

        // 检查完整牌组
        CHECK(player.deckCount == state.deckCount);

        if (player.deckCount == state.deckCount &&
            player.deckCount <= kMaxDeck) {
            for (std::uint16_t i = 0; i < player.deckCount; ++i) {
                CHECK(player.deck[i] == state.deck[i]);
            }
        }

        // 检查遗物
        CHECK(player.relicCount == state.relicCount);

        if (player.relicCount == state.relicCount &&
            player.relicCount <= kMaxRelics) {
            for (std::uint8_t i = 0; i < player.relicCount; ++i) {
                CHECK(player.relics[i] == state.relics[i]);
            }
        }

        // 检查生成配置没有改变冒险进度
        CHECK(adventure.State().currentNode == oldNode);
        CHECK(adventure.State().rngState == oldRngState);
        CHECK(!adventure.State().nodes[oldNode].cleared);
        CHECK(!adventure.State().reward.pending);

        // 验证配置能够被 World 正常接受
        World world = World::Create(config, oldRngState);

        CHECK(world.IsValid());

        if (world.IsValid()) {
            const BattleState& battle = world.State();

            CHECK(battle.playerCount == 1);
            CHECK(battle.enemyCount == 1);
            CHECK(battle.actors[0].characterId == player.characterId);
            CHECK(battle.actors[0].hp == player.hp);
            CHECK(battle.actors[kEnemyActorBase].enemyId == 0);
        }
    }
}

// 测试进入节点及初始可达性
void Test_Adventure_EnterNode() {
    // 无效冒险对象
    Adventure invalid;

    CHECK(invalid.EnterNode(0).code == RunCode::InternalError);

    // 创建合法冒险
    Adventure adventure = Adventure::Create(0, 12345);

    CHECK(adventure.IsValid());
    if (!adventure.IsValid()) {
        return;
    }

    const std::uint32_t oldRngState = adventure.State().rngState;

    // 越界节点
    CHECK(adventure.EnterNode(8).code == RunCode::IndexOutOfRange);
    CHECK(adventure.EnterNode(255).code == RunCode::IndexOutOfRange);

    // 初始状态不能进入节点 2～7
    for (std::uint8_t i = 2; i < 8; ++i) {
        CHECK(adventure.EnterNode(i).code == RunCode::NodeNotReachable);
        CHECK(adventure.State().currentNode == kNoNode);
    }

    // 合法进入节点 0
    CHECK(adventure.EnterNode(0).code == RunCode::Ok);
    CHECK(adventure.State().currentNode == 0);
    CHECK(!adventure.State().nodes[0].cleared);
    CHECK(!adventure.State().reward.pending);

    // 战斗未完成时不能进入后继节点
    CHECK(adventure.EnterNode(2).code == RunCode::NodeNotReachable);

    // 不能重复进入当前节点
    CHECK(adventure.EnterNode(0).code == RunCode::NodeNotReachable);

    // 不能进入另一条起始分支
    CHECK(adventure.EnterNode(1).code == RunCode::NodeNotReachable);

    // 非法操作不得改变当前位置和随机状态
    CHECK(adventure.State().currentNode == 0);
    CHECK(adventure.State().rngState == oldRngState);
    CHECK(!adventure.State().nodes[0].cleared);
    CHECK(!adventure.State().reward.pending);

    // 测试另一条初始路径
    Adventure other = Adventure::Create(1, 12345);

    CHECK(other.IsValid());
    if (!other.IsValid()) {
        return;
    }

    CHECK(other.EnterNode(1).code == RunCode::Ok);
    CHECK(other.State().currentNode == 1);
    CHECK(!other.State().nodes[1].cleared);

    CHECK(other.EnterNode(2).code == RunCode::NodeNotReachable);
}

void Test_Adventure_Create() {
    // 测试两个合法角色的初始化
    CHECK(kCharacterCount >= 2);
    if (kCharacterCount < 2) {
        return;
    }

    for (std::uint8_t id = 0; id < 2; ++id) {
        Adventure adventure = Adventure::Create(id, 12345);

        CHECK(adventure.IsValid());
        if (!adventure.IsValid()) {
            continue;
        }

        const RunState& state = adventure.State();
        const CharacterDef& character = kCharacters[id];

        // 检查角色属性
        CHECK(state.characterId == id);
        CHECK(state.hp == character.maxHp);
        CHECK(state.maxHp == character.maxHp);

        // 检查初始牌组数量
        CHECK(state.deckCount == character.starterCount);

        // 检查洗牌前后的卡牌组成是否一致
        if (state.deckCount == character.starterCount &&
            state.deckCount <= kMaxStarterCards) {
            for (std::uint16_t i = 0; i < kCardCount; ++i) {
                int expectedCount = 0;
                int actualCount = 0;

                for (std::uint16_t j = 0; j < state.deckCount; ++j) {
                    if (character.starterDeck[j] == i) {
                        ++expectedCount;
                    }
                    if (state.deck[j] == i) {
                        ++actualCount;
                    }
                }

                CHECK(actualCount == expectedCount);
            }
        }

        // 检查初始遗物
        CHECK(state.relicCount == 1);
        CHECK(state.relics[0] == 0);

        // 检查地图和初始位置
        CHECK(state.nodeCount == 8);
        CHECK(state.currentNode == kNoNode);

        // 检查奖励状态
        CHECK(!state.reward.pending);
        CHECK(state.reward.count == 0);

        // 检查冒险结果
        CHECK(state.outcome == RunOutcome::Ongoing);

        // 检查初始统计
        CHECK(state.stats.battlesWon == 0);
        CHECK(state.stats.roundsPlayed == 0);
        CHECK(state.stats.damageDealt == 0);

        // 检查地图拓扑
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

            CHECK(node.layer == expectedLayer[i]);
            CHECK(node.kind == static_cast<std::uint8_t>(expectedKind[i]));
            CHECK(node.nextCount == expectedNextCount[i]);
            CHECK(node.next[0] == expectedNext[i][0]);
            CHECK(node.next[1] == expectedNext[i][1]);
            CHECK(!node.cleared);
        }
    }

    // 测试非法角色
    CHECK(!Adventure::Create(kCharacterCount, 12345).IsValid());
    CHECK(!Adventure::Create(255, 12345).IsValid());

    // 测试相同种子的随机确定性
    Adventure a = Adventure::Create(0, 12345);
    Adventure b = Adventure::Create(0, 12345);

    CHECK(a.IsValid());
    CHECK(b.IsValid());

    if (!a.IsValid() || !b.IsValid()) {
        return;
    }

    CHECK(a.State().rngState == b.State().rngState);
    CHECK(a.State().deckCount == b.State().deckCount);

    if (a.State().deckCount == b.State().deckCount &&
        a.State().deckCount <= kMaxDeck) {
        for (std::uint16_t i = 0; i < a.State().deckCount; ++i) {
            CHECK(a.State().deck[i] == b.State().deck[i]);
        }
    }

    // §9 第 1 条：固定两组种子，既检查牌序差异，也检查洗牌消耗。
    Adventure other = Adventure::Create(0, 54321);
    CHECK(other.IsValid());
    CHECK(a.State().rngState == 0x8CA71E78u);
    CHECK(other.State().rngState == 0x666D1A19u);

    // 种子 12345 对 10 张初始牌的固定排列，用原下标而非卡牌 ID 对照。
    const CardId* starter = kCharacters[0].starterDeck;
    const CardId expected[] = {
        starter[1], starter[8], starter[2], starter[4], starter[7],
        starter[6], starter[5], starter[9], starter[3], starter[0]
    };
    CHECK(std::equal(expected, expected + 10, a.State().deck));
    CHECK(a.State().deckCount == other.State().deckCount);
    if (a.State().deckCount == other.State().deckCount &&
        a.State().deckCount <= kMaxDeck) {
        CHECK(!std::equal(a.State().deck, a.State().deck + a.State().deckCount,
                          other.State().deck));
    }

    // 测试零种子
    Adventure zeroSeed = Adventure::Create(0, 0);

    CHECK(zeroSeed.IsValid());
    CHECK(zeroSeed.State().rngState != 0);
}