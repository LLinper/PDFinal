#include "TestRunner.h"
#include "core/Core.h"
#include "core/Content.h"
#include "../core/src/AdventureInternal.h"

#include <algorithm>
#include <initializer_list>

using namespace core;

namespace {

// D1 的 S00–S12 两次分叉：上面走 1-1 / 1-3，下面走 2-1 / 2-4；中间共用
// 小BOSS、宝箱、营火、首领，任何一条完整路线都是 9 个节点。
constexpr std::uint8_t kTopRoute[9] = {0, 1, 2, 5, 6, 7, 8, 11, 12};
constexpr std::uint8_t kBottomRoute[9] = {0, 3, 4, 5, 6, 9, 10, 11, 12};

bool IsKind(const MapNode& node, NodeKind kind) {
    return node.kind == static_cast<std::uint8_t>(kind);
}

// 用 World 创建初始战局，再构造指定战果，单独验证冒险结算。
bool MakeFinalBattleState(
    const Adventure& adventure,
    Outcome outcome,
    std::int16_t hp,
    BattleState& final) {
    World world = World::Create(
        adventure.MakeBattleConfig(),
        adventure.State().rngState);

    CHECK(world.IsValid());
    if (!world.IsValid()) return false;

    final = world.State();
    final.phase = Phase::BattleOver;
    final.outcome = outcome;
    final.round = 3;
    final.actors[kPlayerActorBase].hp = hp;

    if (outcome == Outcome::Victory) {
        // 群敌：必须所有敌人槽都归零才是有利的战果。
        for (std::uint8_t i = 0; i < final.enemyCount; ++i) {
            final.actors[kEnemyActorBase + i].hp = 0;
        }
    }
    return true;
}

// 当前战斗节点：真建一场（单敌或群敌）→ 全灭结局 → 回到冒险。
bool WinCurrentBattle(Adventure& adventure, std::int16_t hp, std::uint8_t pick) {
    BattleState final{};
    if (!MakeFinalBattleState(adventure, Outcome::Victory, hp, final)) return false;
    CHECK(adventure.ApplyBattleResult(final).code == RunCode::Ok);
    if (adventure.State().reward.pending) {
        CHECK(adventure.ChooseReward(pick).code == RunCode::Ok);
    }
    return adventure.State().outcome == RunOutcome::Ongoing;
}

}  // namespace

void Test_Adventure_SnapshotIgnoresSlots() {
    Adventure adventure = Adventure::Create(0, 12345);
    CHECK(adventure.IsValid());
    if (!adventure.IsValid()) return;

    RunSnapshot snapshot = adventure.Save();
    CHECK(snapshot.version == kSnapshotVersion);
    CHECK(snapshot.version == 5);
    CHECK(snapshot.state.deckCount < kMaxDeck);
    CHECK(snapshot.state.nodeCount < kMaxMapNodes);
    if (snapshot.state.deckCount >= kMaxDeck ||
        snapshot.state.nodeCount >= kMaxMapNodes) {
        return;
    }

    // 无效槽不承载状态：改它们既不参与校验和，也不影响 Load。
    snapshot.state.deck[snapshot.state.deckCount] = 65535;
    snapshot.state.nodes[snapshot.state.nodeCount].kind = 255;
    snapshot.state.nodes[snapshot.state.nodeCount].encounter.enemyCount = 255;
    snapshot.state.nodes[snapshot.state.nodeCount].cleared = true;
    snapshot.state.reward.cards[0] = 65535;

    Adventure restored;
    const bool loaded = restored.Load(snapshot);
    CHECK(loaded);
    if (loaded) {
        CHECK(restored.IsValid());
        CHECK(restored.Save().checksum == snapshot.checksum);
    }
}

void Test_Adventure_SnapshotReject() {
    Adventure adventure = Adventure::Create(0, 12345);
    CHECK(adventure.IsValid());
    if (!adventure.IsValid()) return;

    const RunSnapshot before = adventure.Save();
    const std::uint32_t checksum = before.checksum;
    RunSnapshot bad = before;

    // v0.1-beta 的 v4 快照不迁：直接按版本拒绝。
    bad.version = 4;
    CHECK(!adventure.Load(bad));
    CHECK(adventure.Save().checksum == checksum);

    bad = before;
    ++bad.version;
    CHECK(!adventure.Load(bad));
    CHECK(adventure.Save().checksum == checksum);

    bad = before;
    bad.checksum ^= 1u;
    CHECK(!adventure.Load(bad));
    CHECK(adventure.Save().checksum == checksum);

    // 以下破坏语义，但保留版本并重算校验和，确保不是“只靠 checksum 挡”。
    bad = before;
    bad.state.chapterId = kChapterCount;
    bad.checksum = RunChecksum(bad.state);
    CHECK(!adventure.Load(bad));
    CHECK(adventure.Save().checksum == checksum);

    bad = before;
    bad.state.characterId = 255;
    bad.checksum = RunChecksum(bad.state);
    CHECK(!adventure.Load(bad));
    CHECK(adventure.Save().checksum == checksum);

    bad = before;
    bad.state.deckCount = kMaxDeck + 1;
    bad.checksum = RunChecksum(bad.state);
    CHECK(!adventure.Load(bad));
    CHECK(adventure.Save().checksum == checksum);

    bad = before;
    bad.state.relicCount = kMaxRelics + 1;
    bad.checksum = RunChecksum(bad.state);
    CHECK(!adventure.Load(bad));
    CHECK(adventure.Save().checksum == checksum);

    bad = before;
    bad.state.nodeCount = kMaxMapNodes + 1;
    bad.checksum = RunChecksum(bad.state);
    CHECK(!adventure.Load(bad));
    CHECK(adventure.Save().checksum == checksum);

    bad = before;
    bad.state.nodes[0].nextCount = 3;
    bad.checksum = RunChecksum(bad.state);
    CHECK(!adventure.Load(bad));
    CHECK(adventure.Save().checksum == checksum);

    bad = before;
    bad.state.deck[0] = kCardCount;
    bad.checksum = RunChecksum(bad.state);
    CHECK(!adventure.Load(bad));
    CHECK(adventure.Save().checksum == checksum);

    bad = before;
    bad.state.nodes[0].next[0] = 255;
    bad.checksum = RunChecksum(bad.state);
    CHECK(!adventure.Load(bad));
    CHECK(adventure.Save().checksum == checksum);

    bad = before;
    bad.state.reward.count = kMaxRewardChoices + 1;
    bad.checksum = RunChecksum(bad.state);
    CHECK(!adventure.Load(bad));
    CHECK(adventure.Save().checksum == checksum);

    bad = before;
    bad.state.hp = -1;
    bad.checksum = RunChecksum(bad.state);
    CHECK(!adventure.Load(bad));
    CHECK(adventure.Save().checksum == checksum);

    bad = before;
    bad.state.relics[0] = kRelicCount;
    bad.checksum = RunChecksum(bad.state);
    CHECK(!adventure.Load(bad));
    CHECK(adventure.Save().checksum == checksum);

    // 后继下标合法，但改动后的边不再与 ChapterDef 蓝图一致。
    bad = before;
    bad.state.nodes[0].next[0] = 7;
    bad.checksum = RunChecksum(bad.state);
    CHECK(!adventure.Load(bad));
    CHECK(adventure.Save().checksum == checksum);

    // 遭遇被改：即使下标仍在容量内，也必须与蓝图完全相同。
    bad = before;
    bad.state.nodes[2].encounter.enemyIds[0] = kEnemyCount;
    bad.checksum = RunChecksum(bad.state);
    CHECK(!adventure.Load(bad));
    CHECK(adventure.Save().checksum == checksum);

    bad = before;
    bad.state.nodes[8].encounter.enemyCount = 1;
    bad.checksum = RunChecksum(bad.state);
    CHECK(!adventure.Load(bad));
    CHECK(adventure.Save().checksum == checksum);

    // 入口只有 S00：不能跳过前置直接站在 S03。
    bad = before;
    bad.state.currentNode = 3;
    bad.checksum = RunChecksum(bad.state);
    CHECK(!adventure.Load(bad));
    CHECK(adventure.Save().checksum == checksum);

    // 首领尚未击败，不能标成胜利。
    bad = before;
    bad.state.outcome = RunOutcome::Victory;
    bad.checksum = RunChecksum(bad.state);
    CHECK(!adventure.Load(bad));
    CHECK(adventure.Save().checksum == checksum);

    // 胜场数必须等于已完成的战斗节点数。
    bad = before;
    bad.state.stats.battlesWon = 1;
    bad.checksum = RunChecksum(bad.state);
    CHECK(!adventure.Load(bad));
    CHECK(adventure.Save().checksum == checksum);

    // 尚未开宝箱，不能持有宝箱遗物。
    bad = before;
    bad.state.relics[1] = 1;
    bad.state.relicCount = 2;
    bad.checksum = RunChecksum(bad.state);
    CHECK(!adventure.Load(bad));
    CHECK(adventure.Save().checksum == checksum);

    CHECK(adventure.IsValid());
    CHECK(adventure.State().currentNode == kNoNode);
    CHECK(adventure.Save().checksum == checksum);
}

void Test_Adventure_SnapshotInvalidSource() {
    Adventure invalid;
    Adventure restored;
    CHECK(!restored.Load(invalid.Save()));
    CHECK(!restored.IsValid());
}

void Test_Adventure_SnapshotReward() {
    Adventure original = Adventure::Create(0, 12345);
    CHECK(original.IsValid());
    if (!original.IsValid()) return;

    CHECK(original.EnterNode(0).code == RunCode::Ok);
    BattleState final{};
    if (!MakeFinalBattleState(original, Outcome::Victory, 30, final)) return;
    CHECK(original.ApplyBattleResult(final).code == RunCode::Ok);
    CHECK(original.State().reward.pending);

    RunSnapshot snapshot = original.Save();
    Adventure target = original;
    RunSnapshot bad = snapshot;
    bad.state.reward.count = kMaxRewardChoices + 1;
    bad.checksum = RunChecksum(bad.state);
    CHECK(!target.Load(bad));
    CHECK(target.Save().checksum == snapshot.checksum);

    target = original;
    bad = snapshot;
    bad.state.reward.cards[1] = bad.state.reward.cards[0];
    bad.checksum = RunChecksum(bad.state);
    CHECK(!target.Load(bad));
    CHECK(target.Save().checksum == snapshot.checksum);

    Adventure restored;
    const bool loaded = restored.Load(snapshot);
    CHECK(loaded);
    if (!loaded) return;

    CHECK(restored.State().hp == 30);
    CHECK(restored.State().currentNode == 0);
    CHECK(restored.State().nodes[0].cleared);
    CHECK(restored.State().reward.pending);
    CHECK(restored.State().reward.kind == RewardKind::Card);
    CHECK(restored.State().reward.count == 3);
    CHECK(restored.State().rngState == original.State().rngState);
    for (std::uint8_t i = 0; i < 3; ++i) {
        CHECK(restored.State().reward.cards[i] == original.State().reward.cards[i]);
    }

    // 待选时不能跳过奖励直接走 S00→S01。
    CHECK(restored.EnterNode(1).code == RunCode::NotPending);
    CHECK(original.ChooseReward(1).code == RunCode::Ok);
    CHECK(restored.ChooseReward(1).code == RunCode::Ok);
    CHECK(original.EnterNode(1).code == RunCode::Ok);
    CHECK(restored.EnterNode(1).code == RunCode::Ok);
    CHECK(original.Save().checksum == restored.Save().checksum);
}

void Test_Adventure_SnapshotRoundtrip() {
    Adventure original = Adventure::Create(0, 12345);
    CHECK(original.IsValid());
    if (!original.IsValid()) return;

    RunSnapshot snapshot = original.Save();
    CHECK(snapshot.version == kSnapshotVersion);

    Adventure restored;
    CHECK(!restored.IsValid());
    const bool loaded = restored.Load(snapshot);
    CHECK(loaded);
    if (!loaded) return;
    CHECK(restored.IsValid());

    const RunState& a = original.State();
    const RunState& b = restored.State();
    CHECK(a.chapterId == b.chapterId);
    CHECK(a.chapterId == 0);
    CHECK(a.characterId == b.characterId);
    CHECK(a.hp == b.hp);
    CHECK(a.maxHp == b.maxHp);
    CHECK(a.deckCount == b.deckCount);
    CHECK(a.relicCount == b.relicCount);
    for (std::uint16_t i = 0; i < a.deckCount; ++i) {
        CHECK(a.deck[i] == b.deck[i]);
    }
    for (std::uint8_t i = 0; i < a.relicCount; ++i) {
        CHECK(a.relics[i] == b.relics[i]);
    }
    CHECK(a.currentNode == b.currentNode);
    CHECK(a.nodeCount == b.nodeCount);
    CHECK(a.outcome == b.outcome);
    CHECK(a.rngState == b.rngState);
    for (std::uint8_t i = 0; i < a.nodeCount; ++i) {
        CHECK(a.nodes[i].kind == b.nodes[i].kind);
        CHECK(a.nodes[i].layer == b.nodes[i].layer);
        CHECK(a.nodes[i].nextCount == b.nodes[i].nextCount);
        CHECK(a.nodes[i].cleared == b.nodes[i].cleared);
        CHECK(a.nodes[i].encounter.enemyCount == b.nodes[i].encounter.enemyCount);
        for (std::uint8_t j = 0; j < a.nodes[i].nextCount; ++j) {
            CHECK(a.nodes[i].next[j] == b.nodes[i].next[j]);
        }
        for (std::uint8_t j = 0; j < a.nodes[i].encounter.enemyCount; ++j) {
            CHECK(a.nodes[i].encounter.enemyIds[j] ==
                  b.nodes[i].encounter.enemyIds[j]);
        }
    }
    CHECK(restored.Save().checksum == snapshot.checksum);
}

void Test_Adventure_FullChapter() {
    // 两个角色各走一条完整路线：上支路 0-1-2-5-6-7-8-11-12，
    // 下支路 0-3-4-5-6-9-10-11-12。每条都 9 节点，只有 1 次宝箱。
    for (std::uint8_t id = 0; id < 2; ++id) {
        Adventure adventure = Adventure::Create(id, 12345);
        CHECK(adventure.IsValid());
        if (!adventure.IsValid()) continue;

        const std::uint8_t* path = id == 0 ? kTopRoute : kBottomRoute;
        const std::uint16_t starterCount = adventure.State().deckCount;
        std::uint8_t treasureCount = 0;
        std::uint8_t battleCount = 0;
        std::uint8_t cardRewards = 0;
        bool completed = true;

        for (std::uint8_t step = 0; step < 9; ++step) {
            const std::uint8_t nodeIndex = path[step];
            const std::int16_t hpBefore = adventure.State().hp;
            const RunResult enter = adventure.EnterNode(nodeIndex);
            CHECK(enter.code == RunCode::Ok);
            if (enter.code != RunCode::Ok) {
                completed = false;
                break;
            }

            const RunState& state = adventure.State();
            const MapNode& node = state.nodes[nodeIndex];
            CHECK(state.currentNode == nodeIndex);

            if (IsKind(node, NodeKind::Rest)) {
                const int expected = hpBefore + OneSeventhRecovery(state.maxHp);
                CHECK(state.hp == (expected > state.maxHp ? state.maxHp : expected));
                CHECK(state.nodes[nodeIndex].cleared);
                CHECK(!state.reward.pending);
                CHECK(adventure.MakeBattleConfig().enemyCount == 0);
                continue;
            }

            if (IsKind(node, NodeKind::Treasure)) {
                CHECK(state.reward.pending);
                CHECK(state.reward.kind == RewardKind::Relic);
                CHECK(state.reward.count == 3);
                CHECK(adventure.ChooseReward(0).code == RunCode::Ok);
                ++treasureCount;
                CHECK(state.relicCount == 1 + treasureCount);
                continue;
            }

            // 战斗节点：配置必须来自当前节点的遭遇（1 / 2 / 3 个敌人）。
            const BattleConfig config = adventure.MakeBattleConfig();
            CHECK(config.playerCount == 1);
            CHECK(config.enemyCount == node.encounter.enemyCount);
            CHECK(config.enemyCount >= 1 &&
                  config.enemyCount <= kMaxEncounterEnemies);
            for (std::uint8_t e = 0; e < config.enemyCount; ++e) {
                CHECK(config.enemyIds[e] == node.encounter.enemyIds[e]);
            }

            BattleState final{};
            // 除最后 Boss 外，固定以 30 血胜利；到 Boss 时带的是营火后的血量。
            const std::int16_t hpAfter = IsKind(node, NodeKind::Boss)
                                             ? state.hp
                                             : static_cast<std::int16_t>(30);
            if (!MakeFinalBattleState(adventure, Outcome::Victory, hpAfter, final)) {
                completed = false;
                break;
            }
            const RunResult apply = adventure.ApplyBattleResult(final);
            CHECK(apply.code == RunCode::Ok);
            if (apply.code != RunCode::Ok) {
                completed = false;
                break;
            }
            ++battleCount;

            if (IsKind(node, NodeKind::Battle)) {
                CHECK(state.reward.pending);
                CHECK(state.reward.kind == RewardKind::Card);
                CHECK(adventure.ChooseReward(0).code == RunCode::Ok);
                ++cardRewards;
            } else {
                CHECK(!state.reward.pending);
                CHECK(state.reward.count == 0);
                CHECK(state.outcome == RunOutcome::Victory);
            }
        }

        CHECK(completed);
        if (!completed) continue;

        const RunState& state = adventure.State();
        CHECK(state.outcome == RunOutcome::Victory);
        CHECK(state.currentNode == 12);
        CHECK(state.nodes[12].cleared);
        CHECK(state.hp == 40);  // 上一场30 → 营火回复10 → 首领不再回血
        CHECK(battleCount == 7);       // 6 场普通/群敌/小Boss + 最终 Boss
        CHECK(treasureCount == 1);     // 本图只有 S06 一张宝箱
        CHECK(cardRewards == 6);       // 最终 Boss 不发牌
        CHECK(state.deckCount == starterCount + 6);
        CHECK(state.relicCount == 2);  // 1 初始 + 1 宝箱
        CHECK(state.stats.battlesWon == 7);
        CHECK(state.stats.roundsPlayed == 21);

        for (std::uint8_t i = 0; i < state.nodeCount; ++i) {
            const bool onPath = std::find(path, path + 9, i) != path + 9;
            CHECK(state.nodes[i].cleared == onPath);
        }

        CHECK(adventure.EnterNode(0).code == RunCode::RunOver);
        CHECK(adventure.ChooseReward(0).code == RunCode::RunOver);
        CHECK(adventure.SkipReward().code == RunCode::RunOver);
    }
}

void Test_Adventure_ChooseRelic() {
    Adventure adventure = Adventure::Create(0, 12345);
    CHECK(adventure.IsValid());
    if (!adventure.IsValid()) return;

    // 沿上支路打完前四场，走到 S06 宝箱：S00→S01→S02→S05→S06。
    const std::uint8_t beforeChest[4] = {0, 1, 2, 5};
    for (std::uint8_t node : beforeChest) {
        CHECK(adventure.EnterNode(node).code == RunCode::Ok);
        CHECK(WinCurrentBattle(adventure, 30, 0));
    }
    const std::uint32_t oldRngState = adventure.State().rngState;

    const RunResult result = adventure.EnterNode(6);
    CHECK(result.code == RunCode::Ok);
    if (result.code != RunCode::Ok) return;
    const RunState& state = adventure.State();
    CHECK(state.currentNode == 6);
    CHECK(state.nodes[6].cleared);
    CHECK(state.reward.pending);
    CHECK(state.reward.kind == RewardKind::Relic);
    CHECK(state.reward.count == 3);
    CHECK(state.rngState != oldRngState);  // 宝箱候选消耗同一个 Rng
    bool seen[6]{};
    for (std::uint8_t i = 0; i < 3; ++i) {
        const RelicId relic = state.reward.relics[i];
        CHECK(relic >= 1 && relic <= 5);
        if (relic >= 1 && relic <= 5) {
            CHECK(!seen[relic]);
            seen[relic] = true;
        }
    }
    CHECK(std::count(seen + 1, seen + 6, true) == 3);  // 五件未拥有遗物中无放回抽三件
    CHECK(adventure.MakeBattleConfig().enemyCount == 0);

    CHECK(adventure.EnterNode(7).code == RunCode::NotPending);
    const std::uint8_t oldRelicCount = state.relicCount;
    const RelicId selectedRelic = state.reward.relics[1];
    const std::uint32_t oldRngState2 = state.rngState;
    CHECK(adventure.ChooseReward(3).code == RunCode::IndexOutOfRange);
    CHECK(state.relicCount == oldRelicCount);
    CHECK(state.reward.pending);

    CHECK(adventure.ChooseReward(1).code == RunCode::Ok);
    CHECK(state.relicCount == oldRelicCount + 1);
    CHECK(state.relics[oldRelicCount] == selectedRelic);
    CHECK(!state.reward.pending);
    CHECK(state.reward.count == 0);
    CHECK(state.rngState == oldRngState2);
    CHECK(adventure.ChooseReward(1).code == RunCode::NotPending);

    // 从 S06 不能跳过 S07/S09 直达 S11。
    CHECK(adventure.EnterNode(11).code == RunCode::NodeNotReachable);
    CHECK(adventure.EnterNode(7).code == RunCode::Ok);
    BattleConfig config = adventure.MakeBattleConfig();
    CHECK(config.enemyCount == 1);
    CHECK(config.enemyIds[0] == 0);
    CHECK(config.players[0].hp == 30);
    CHECK(config.players[0].deckCount == state.deckCount);
    CHECK(config.players[0].relicCount == state.relicCount);
    CHECK(config.players[0].relics[oldRelicCount] == selectedRelic);
}

void Test_Adventure_ChooseCard() {
    Adventure adventure = Adventure::Create(0, 12345);
    CHECK(adventure.IsValid());
    if (!adventure.IsValid()) return;

    CHECK(adventure.ChooseReward(0).code == RunCode::NotPending);
    CHECK(adventure.EnterNode(0).code == RunCode::Ok);
    BattleState final{};
    if (!MakeFinalBattleState(adventure, Outcome::Victory, 30, final)) return;
    CHECK(adventure.ApplyBattleResult(final).code == RunCode::Ok);

    const RunState& state = adventure.State();
    CHECK(state.reward.pending);
    CHECK(state.reward.kind == RewardKind::Card);
    CHECK(state.reward.count == 3);

    const std::uint16_t oldDeckCount = state.deckCount;
    const std::uint32_t oldRngState = state.rngState;
    const CardId selectedCard = state.reward.cards[1];
    CHECK(adventure.ChooseReward(3).code == RunCode::IndexOutOfRange);
    CHECK(state.reward.pending);
    CHECK(state.deckCount == oldDeckCount);

    CHECK(adventure.ChooseReward(1).code == RunCode::Ok);
    CHECK(state.deckCount == oldDeckCount + 1);
    CHECK(state.deck[oldDeckCount] == selectedCard);
    CHECK(!state.reward.pending);
    CHECK(state.reward.count == 0);
    CHECK(state.rngState == oldRngState);
    CHECK(adventure.ChooseReward(1).code == RunCode::NotPending);

    // S00 后可以走 S01；奖励界面不再弹第二次。
    CHECK(adventure.EnterNode(1).code == RunCode::Ok);
}

void Test_Adventure_SkipCardReward() {
    Adventure invalid;
    CHECK(invalid.SkipReward().code == RunCode::InternalError);

    Adventure adventure = Adventure::Create(0, 12345);
    CHECK(adventure.IsValid());
    if (!adventure.IsValid()) return;

    CHECK(adventure.SkipReward().code == RunCode::NotPending);
    CHECK(adventure.EnterNode(0).code == RunCode::Ok);
    BattleState final{};
    if (!MakeFinalBattleState(adventure, Outcome::Victory, 30, final)) return;
    CHECK(adventure.ApplyBattleResult(final).code == RunCode::Ok);

    const RunState& state = adventure.State();
    CHECK(state.reward.pending);
    CHECK(state.reward.kind == RewardKind::Card);
    CHECK(state.reward.count == 3);
    const std::uint16_t oldDeckCount = state.deckCount;
    const std::uint8_t oldRelicCount = state.relicCount;
    const std::uint32_t oldRngState = state.rngState;

    CHECK(adventure.SkipReward().code == RunCode::Ok);
    CHECK(!state.reward.pending);
    CHECK(state.reward.count == 0);
    CHECK(state.deckCount == oldDeckCount);
    CHECK(state.relicCount == oldRelicCount);
    CHECK(state.rngState == oldRngState);
    CHECK(state.outcome == RunOutcome::Ongoing);
    CHECK(adventure.SkipReward().code == RunCode::NotPending);
    CHECK(adventure.ChooseReward(0).code == RunCode::NotPending);

    const RunSnapshot snapshot = adventure.Save();
    Adventure restored;
    const bool loaded = restored.Load(snapshot);
    CHECK(loaded);
    if (loaded) {
        CHECK(!restored.State().reward.pending);
        CHECK(restored.State().deckCount == oldDeckCount);
        CHECK(restored.Save().checksum == snapshot.checksum);
    }

    // 跳过也算完成本次选择，S00 后可以正常进入 S01。
    CHECK(adventure.EnterNode(1).code == RunCode::Ok);
    CHECK(adventure.State().currentNode == 1);
}

void Test_Adventure_SkipRelicReward() {
    Adventure adventure = Adventure::Create(0, 12345);
    CHECK(adventure.IsValid());
    if (!adventure.IsValid()) return;

    const std::uint8_t beforeChest[4] = {0, 1, 2, 5};
    for (std::uint8_t node : beforeChest) {
        CHECK(adventure.EnterNode(node).code == RunCode::Ok);
        CHECK(WinCurrentBattle(adventure, 30, 0));
    }
    CHECK(adventure.EnterNode(6).code == RunCode::Ok);
    const RunState& state = adventure.State();
    CHECK(state.reward.pending);
    CHECK(state.reward.kind == RewardKind::Relic);
    CHECK(state.reward.count == 3);

    const std::uint16_t oldDeckCount = state.deckCount;
    const std::uint8_t oldRelicCount = state.relicCount;
    const std::uint32_t oldRngState = state.rngState;
    CHECK(adventure.SkipReward().code == RunCode::Ok);
    CHECK(!state.reward.pending);
    CHECK(state.reward.count == 0);
    CHECK(state.deckCount == oldDeckCount);
    CHECK(state.relicCount == oldRelicCount);
    CHECK(state.rngState == oldRngState);
    CHECK(adventure.SkipReward().code == RunCode::NotPending);
    CHECK(adventure.ChooseReward(0).code == RunCode::NotPending);

    // 跳过一个宝箱后，遗物少于“初始+宝箱数”仍是合法快照。
    const RunSnapshot snapshot = adventure.Save();
    Adventure restored;
    const bool loaded = restored.Load(snapshot);
    CHECK(loaded);
    if (loaded) {
        CHECK(!restored.State().reward.pending);
        CHECK(restored.State().relicCount == oldRelicCount);
        CHECK(restored.Save().checksum == snapshot.checksum);
    }

    CHECK(adventure.EnterNode(7).code == RunCode::Ok);
    const BattleConfig config = adventure.MakeBattleConfig();
    CHECK(config.enemyCount == 1);
    CHECK(config.players[0].relicCount == oldRelicCount);
    CHECK(config.players[0].deckCount == oldDeckCount);
}

// §6.3、§9 第 7 条：只有未满的牌组才发奖励、消耗随机数。
static void CheckDeckLimit(const Adventure& entered, std::uint16_t count) {
    RunSnapshot snapshot = entered.Save();
    CHECK(count <= kMaxDeck && snapshot.state.deckCount <= count);
    if (count > kMaxDeck || snapshot.state.deckCount > count) return;
    while (snapshot.state.deckCount < count) {
        snapshot.state.deck[snapshot.state.deckCount++] = snapshot.state.deck[0];
    }
    snapshot.checksum = RunChecksum(snapshot.state);

    Adventure adventure;
    const bool loaded = adventure.Load(snapshot);
    CHECK(loaded);
    if (!loaded) return;

    BattleState final{};
    if (!MakeFinalBattleState(adventure, Outcome::Victory, 30, final)) return;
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
    CHECK(adventure.EnterNode(1).code == RunCode::Ok);
}

void Test_Adventure_RewardDeterministic() {
    Adventure a = Adventure::Create(0, 12345);
    Adventure b = Adventure::Create(0, 12345);
    CHECK(a.IsValid());
    CHECK(b.IsValid());
    if (!a.IsValid() || !b.IsValid()) return;

    CHECK(a.EnterNode(0).code == RunCode::Ok);
    CHECK(b.EnterNode(0).code == RunCode::Ok);
    BattleState final{};
    if (!MakeFinalBattleState(a, Outcome::Victory, 30, final)) return;

    CheckDeckLimit(a, kMaxDeck - 1);
    CheckDeckLimit(a, kMaxDeck);

    Adventure first = a;
    Adventure second = a;
    BattleState changed = final;
    changed.rngState = 1u;
    CHECK(first.ApplyBattleResult(changed).code == RunCode::Ok);
    changed.rngState = 2u;
    CHECK(second.ApplyBattleResult(changed).code == RunCode::Ok);

    const CardId* pool = kCharacters[0].pool;
    const CardId expectedFirst[] = {pool[2], pool[4], pool[7]};
    const CardId expectedSecond[] = {pool[6], pool[8], pool[1]};
    const RewardChoice& r1 = first.State().reward;
    const RewardChoice& r2 = second.State().reward;
    CHECK(r1.pending && r1.count == 3);
    CHECK(r2.pending && r2.count == 3);
    CHECK(!std::equal(r1.cards, r1.cards + 3, r2.cards));
    CHECK(std::equal(r1.cards, r1.cards + 3, expectedFirst));
    CHECK(std::equal(r2.cards, r2.cards + 3, expectedSecond));
    CHECK(first.State().rngState == 0x19F91CB2u);
    CHECK(second.State().rngState == 0x538F61B6u);

    const std::uint32_t before = final.rngState;
    CHECK(a.ApplyBattleResult(final).code == RunCode::Ok);
    CHECK(b.ApplyBattleResult(final).code == RunCode::Ok);
    CHECK(a.State().rngState != before);
    CHECK(a.State().rngState == b.State().rngState);
    CHECK(a.State().reward.count == 3);
    CHECK(b.State().reward.count == 3);
    for (std::uint8_t i = 0; i < 3; ++i) {
        CHECK(a.State().reward.cards[i] == b.State().reward.cards[i]);
    }
}

void Test_Adventure_InvalidBattleResult() {
    Adventure adventure = Adventure::Create(0, 12345);
    CHECK(adventure.IsValid());
    if (!adventure.IsValid()) return;

    BattleState final{};
    CHECK(adventure.ApplyBattleResult(final).code == RunCode::NotPending);
    CHECK(adventure.EnterNode(0).code == RunCode::Ok);

    World world = World::Create(adventure.MakeBattleConfig(), adventure.State().rngState);
    CHECK(world.IsValid());
    if (!world.IsValid()) return;
    const RunState before = adventure.State();
    CHECK(adventure.ApplyBattleResult(world.State()).code == RunCode::NotPending);

    if (!MakeFinalBattleState(adventure, Outcome::Victory, 30, final)) return;
    final.actors[kPlayerActorBase].characterId = 255;
    CHECK(adventure.ApplyBattleResult(final).code == RunCode::InternalError);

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
    if (!adventure.IsValid()) return;

    CHECK(adventure.EnterNode(0).code == RunCode::Ok);
    BattleState final{};
    if (!MakeFinalBattleState(adventure, Outcome::Defeat, 0, final)) return;
    CHECK(adventure.ApplyBattleResult(final).code == RunCode::Ok);

    const RunState& state = adventure.State();
    CHECK(state.hp == 0);
    CHECK(state.outcome == RunOutcome::Defeat);
    CHECK(state.stats.battlesWon == 0);
    CHECK(state.stats.roundsPlayed == 3);
    CHECK(state.rngState == final.rngState);
    CHECK(!state.reward.pending);
    CHECK(state.reward.count == 0);
    CHECK(adventure.EnterNode(2).code == RunCode::RunOver);
    CHECK(adventure.ApplyBattleResult(final).code == RunCode::RunOver);
    CHECK(adventure.MakeBattleConfig().enemyCount == 0);
}

void Test_Adventure_BattleVictory() {
    Adventure adventure = Adventure::Create(0, 12345);
    CHECK(adventure.IsValid());
    if (!adventure.IsValid()) return;

    CHECK(adventure.EnterNode(0).code == RunCode::Ok);
    const std::uint16_t oldDeckCount = adventure.State().deckCount;
    const std::uint8_t oldRelicCount = adventure.State().relicCount;

    BattleState final{};
    if (!MakeFinalBattleState(adventure, Outcome::Victory, 30, final)) return;
    CHECK(adventure.ApplyBattleResult(final).code == RunCode::Ok);

    const RunState& state = adventure.State();
    CHECK(state.hp == 30);
    CHECK(state.deckCount == oldDeckCount);
    CHECK(state.relicCount == oldRelicCount);
    CHECK(state.stats.battlesWon == 1);
    CHECK(state.stats.roundsPlayed == 3);
    CHECK(state.currentNode == 0);
    CHECK(state.nodes[0].cleared);
    CHECK(state.outcome == RunOutcome::Ongoing);
    CHECK(state.reward.pending);
    CHECK(state.reward.kind == RewardKind::Card);
    CHECK(state.reward.count == 3);
    CHECK(state.reward.cards[0] != state.reward.cards[1]);
    CHECK(state.reward.cards[0] != state.reward.cards[2]);
    CHECK(state.reward.cards[1] != state.reward.cards[2]);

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

    CHECK(adventure.EnterNode(1).code == RunCode::NotPending);
    CHECK(adventure.ApplyBattleResult(final).code == RunCode::NotPending);
    CHECK(state.stats.battlesWon == 1);
    CHECK(state.stats.roundsPlayed == 3);
}

void Test_Adventure_MakeBattleConfig() {
    Adventure invalid;
    CHECK(invalid.MakeBattleConfig().enemyCount == 0);

    for (std::uint8_t id = 0; id < 2; ++id) {
        Adventure adventure = Adventure::Create(id, 12345);
        CHECK(adventure.IsValid());
        if (!adventure.IsValid()) continue;

        CHECK(adventure.MakeBattleConfig().enemyCount == 0);
        const RunResult result = adventure.EnterNode(0);
        CHECK(result.code == RunCode::Ok);
        if (result.code != RunCode::Ok) continue;

        const RunState& state = adventure.State();
        const std::uint32_t oldRngState = state.rngState;
        const std::uint8_t oldNode = state.currentNode;
        BattleConfig config = adventure.MakeBattleConfig();
        CHECK(config.playerCount == 1);
        CHECK(config.enemyCount == 1);
        CHECK(config.enemyIds[0] == 0);

        const PlayerSetup& player = config.players[0];
        CHECK(player.characterId == state.characterId);
        CHECK(player.hp == state.hp);
        CHECK(player.deckCount == state.deckCount);
        CHECK(player.relicCount == state.relicCount);
        if (player.deckCount == state.deckCount && player.deckCount <= kMaxDeck) {
            for (std::uint16_t i = 0; i < player.deckCount; ++i) {
                CHECK(player.deck[i] == state.deck[i]);
            }
        }
        if (player.relicCount == state.relicCount && player.relicCount <= kMaxRelics) {
            for (std::uint8_t i = 0; i < player.relicCount; ++i) {
                CHECK(player.relics[i] == state.relics[i]);
            }
        }
        CHECK(adventure.State().currentNode == oldNode);
        CHECK(adventure.State().rngState == oldRngState);
        CHECK(!adventure.State().nodes[oldNode].cleared);
        CHECK(!adventure.State().reward.pending);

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

void Test_Adventure_EnterNode() {
    Adventure invalid;
    CHECK(invalid.EnterNode(0).code == RunCode::InternalError);

    Adventure adventure = Adventure::Create(0, 12345);
    CHECK(adventure.IsValid());
    if (!adventure.IsValid()) return;

    const std::uint32_t oldRngState = adventure.State().rngState;
    CHECK(adventure.EnterNode(13).code == RunCode::IndexOutOfRange);
    CHECK(adventure.EnterNode(255).code == RunCode::IndexOutOfRange);

    // 唯一入口是 S00；其他 12 个节点开局都不可进。
    for (std::uint8_t i = 1; i < 13; ++i) {
        CHECK(adventure.EnterNode(i).code == RunCode::NodeNotReachable);
        CHECK(adventure.State().currentNode == kNoNode);
    }

    CHECK(adventure.EnterNode(0).code == RunCode::Ok);
    CHECK(adventure.State().currentNode == 0);
    CHECK(!adventure.State().nodes[0].cleared);
    CHECK(!adventure.State().reward.pending);
    CHECK(adventure.EnterNode(1).code == RunCode::NodeNotReachable);
    CHECK(adventure.EnterNode(3).code == RunCode::NodeNotReachable);
    CHECK(adventure.EnterNode(0).code == RunCode::NodeNotReachable);
    CHECK(adventure.State().currentNode == 0);
    CHECK(adventure.State().rngState == oldRngState);
    CHECK(!adventure.State().nodes[0].cleared);

    // 打完 S00 后才出现两个分叉：复制同一进度，分别能进入上/下支路。
    Adventure left = adventure;
    Adventure right = adventure;
    if (!WinCurrentBattle(left, 30, 0)) return;
    if (!WinCurrentBattle(right, 30, 0)) return;
    CHECK(left.EnterNode(1).code == RunCode::Ok);
    CHECK(left.State().currentNode == 1);
    CHECK(right.EnterNode(3).code == RunCode::Ok);
    CHECK(right.State().currentNode == 3);
    CHECK(left.EnterNode(3).code == RunCode::NodeNotReachable);
    CHECK(right.EnterNode(1).code == RunCode::NodeNotReachable);
}

void Test_Adventure_Create() {
    CHECK(kCharacterCount >= 2);
    CHECK(kChapterCount == 1);
    if (kCharacterCount < 2 || kChapterCount != 1) return;
    CHECK(ValidateChapter(kChapters[0]) == nullptr);

    for (std::uint8_t id = 0; id < 2; ++id) {
        Adventure adventure = Adventure::Create(id, 12345);
        CHECK(adventure.IsValid());
        if (!adventure.IsValid()) continue;
        const RunState& state = adventure.State();
        const CharacterDef& character = kCharacters[id];
        CHECK(state.characterId == id);
        CHECK(state.chapterId == 0);
        CHECK(state.hp == character.maxHp);
        CHECK(state.maxHp == character.maxHp);
        CHECK(state.deckCount == character.starterCount);

        if (state.deckCount == character.starterCount &&
            state.deckCount <= kMaxStarterCards) {
            for (std::uint16_t i = 0; i < kCardCount; ++i) {
                int expectedCount = 0;
                int actualCount = 0;
                for (std::uint16_t j = 0; j < state.deckCount; ++j) {
                    if (character.starterDeck[j] == i) ++expectedCount;
                    if (state.deck[j] == i) ++actualCount;
                }
                CHECK(actualCount == expectedCount);
            }
        }
        CHECK(state.relicCount == 1);
        CHECK(state.relics[0] == 0);
        CHECK(state.nodeCount == 13);
        CHECK(state.currentNode == kNoNode);
        CHECK(!state.reward.pending);
        CHECK(state.reward.count == 0);
        CHECK(state.outcome == RunOutcome::Ongoing);
        CHECK(state.stats.battlesWon == 0);
        CHECK(state.stats.roundsPlayed == 0);

        // D1 的拓扑：13 节点、两次菱形分叉、唯一终点 S12。
        const std::uint8_t expectedNext[13][2] = {
            {1, 3}, {2, kNoNode}, {5, kNoNode}, {4, kNoNode}, {5, kNoNode},
            {6, kNoNode}, {7, 9}, {8, kNoNode}, {11, kNoNode}, {10, kNoNode},
            {11, kNoNode}, {12, kNoNode}, {kNoNode, kNoNode}
        };
        const std::uint8_t expectedNextCount[13] = {2,1,1,1,1,1,2,1,1,1,1,1,0};
        const std::uint8_t expectedLayer[13] = {0,1,2,1,2,3,4,5,6,5,6,7,8};
        const NodeKind expectedKind[13] = {
            NodeKind::Battle, NodeKind::Battle, NodeKind::Battle,
            NodeKind::Battle, NodeKind::Battle, NodeKind::Battle,
            NodeKind::Treasure, NodeKind::Battle, NodeKind::Battle,
            NodeKind::Battle, NodeKind::Battle, NodeKind::Rest, NodeKind::Boss
        };
        const std::uint8_t expectedEnemyCount[13] = {1,1,2,1,1,1,0,1,3,3,1,0,1};
        const std::uint16_t expectedEnemyIds[13][kMaxEncounterEnemies] = {
            {0}, {1}, {4,4}, {3}, {1}, {6}, {}, {0}, {5,5,5}, {5,5,5}, {0}, {}, {2}
        };

        for (std::uint8_t i = 0; i < 13; ++i) {
            const MapNode& node = state.nodes[i];
            CHECK(node.layer == expectedLayer[i]);
            CHECK(node.kind == static_cast<std::uint8_t>(expectedKind[i]));
            CHECK(node.nextCount == expectedNextCount[i]);
            CHECK(node.next[0] == expectedNext[i][0]);
            CHECK(node.next[1] == expectedNext[i][1]);
            CHECK(node.encounter.enemyCount == expectedEnemyCount[i]);
            for (std::uint8_t e = 0; e < expectedEnemyCount[i]; ++e) {
                CHECK(node.encounter.enemyIds[e] == expectedEnemyIds[i][e]);
            }
            CHECK(!node.cleared);
        }
        CHECK(state.nodes[2].encounter.enemyIds[0] == state.nodes[2].encounter.enemyIds[1]);
        CHECK(state.nodes[8].encounter.enemyIds[0] == 5);
        CHECK(state.nodes[9].encounter.enemyIds[2] == 5);
        CHECK(state.nodes[12].encounter.enemyIds[0] == 2);
    }

    CHECK(!Adventure::Create(kCharacterCount, 12345).IsValid());
    CHECK(!Adventure::Create(255, 12345).IsValid());

    Adventure a = Adventure::Create(0, 12345);
    Adventure b = Adventure::Create(0, 12345);
    CHECK(a.IsValid());
    CHECK(b.IsValid());
    if (!a.IsValid() || !b.IsValid()) return;
    CHECK(a.State().rngState == b.State().rngState);
    for (std::uint16_t i = 0; i < a.State().deckCount; ++i) {
        CHECK(a.State().deck[i] == b.State().deck[i]);
    }
    Adventure other = Adventure::Create(0, 54321);
    CHECK(other.IsValid());
    CHECK(a.State().rngState == 0x8CA71E78u);
    CHECK(other.State().rngState == 0x666D1A19u);

    const CardId* starter = kCharacters[0].starterDeck;
    const CardId expected[] = {
        starter[1], starter[8], starter[2], starter[4], starter[7],
        starter[6], starter[5], starter[9], starter[3], starter[0]
    };
    CHECK(std::equal(expected, expected + 10, a.State().deck));
    CHECK(!std::equal(a.State().deck, a.State().deck + a.State().deckCount,
                      other.State().deck));
    Adventure zeroSeed = Adventure::Create(0, 0);
    CHECK(zeroSeed.IsValid());
    CHECK(zeroSeed.State().rngState != 0);
}

void Test_Adventure_BlueprintRules() {
    const ChapterDef good = kChapters[0];
    CHECK(ValidateChapter(good) == nullptr);
    ChapterDef bad{};
    CHECK(ValidateChapter(bad) != nullptr);

    bad = good; bad.nodeCount = 0; CHECK(ValidateChapter(bad) != nullptr);
    bad = good; bad.nodeCount = kMaxMapNodes + 1; CHECK(ValidateChapter(bad) != nullptr);
    bad = good; bad.id = kChapterCount; CHECK(ValidateChapter(bad) != nullptr);
    bad = good; bad.name = nullptr; CHECK(ValidateChapter(bad) != nullptr);
    bad = good; bad.entryCount = 0; CHECK(ValidateChapter(bad) != nullptr);
    bad = good; bad.entryCount = kMaxChapterEntries + 1;
    CHECK(ValidateChapter(bad) != nullptr);
    bad = good; bad.entries[0] = good.nodeCount;
    CHECK(ValidateChapter(bad) != nullptr);
    bad = good; bad.entryCount = 2; bad.entries[1] = bad.entries[0];
    CHECK(ValidateChapter(bad) != nullptr);

    bad = good; bad.nodes[0].kind = 255; CHECK(ValidateChapter(bad) != nullptr);
    bad = good; bad.nodes[0].nextCount = 3; CHECK(ValidateChapter(bad) != nullptr);
    bad = good; bad.nodes[0].next[0] = good.nodeCount;
    CHECK(ValidateChapter(bad) != nullptr);
    bad = good; bad.nodes[0].next[0] = 0; CHECK(ValidateChapter(bad) != nullptr);
    bad = good; bad.nodes[0].next[1] = 1; CHECK(ValidateChapter(bad) != nullptr);

    // 只有唯一 Boss 可以无后继；又必须有且仅有一个 Boss。
    bad = good; bad.nodes[11].nextCount = 0;
    CHECK(ValidateChapter(bad) != nullptr);
    bad = good; bad.nodes[12].kind = static_cast<std::uint8_t>(NodeKind::Rest);
    CHECK(ValidateChapter(bad) != nullptr);
    bad = good; bad.nodes[12].nextCount = 1; bad.nodes[12].next[0] = 11;
    CHECK(ValidateChapter(bad) != nullptr);

    // 不可达节点 / 有环（即使环上也有路到 Boss）都必须拒绝。
    bad = good; bad.nodeCount = 14; bad.nodes[13] = good.nodes[8];
    CHECK(ValidateChapter(bad) != nullptr);
    bad = good;
    bad.nodes[11].nextCount = 2;
    bad.nodes[11].next[0] = 12;
    bad.nodes[11].next[1] = 1;
    CHECK(ValidateChapter(bad) != nullptr);

    // 遭遇：战斗节点必须有 1～3 个存在敌人；非战斗节点不能带遭遇。
    bad = good; bad.nodes[0].encounter.enemyCount = 0;
    CHECK(ValidateChapter(bad) != nullptr);
    bad = good; bad.nodes[0].encounter.enemyCount = kMaxEncounterEnemies + 1;
    CHECK(ValidateChapter(bad) != nullptr);
    bad = good; bad.nodes[0].encounter.enemyIds[0] = kEnemyCount;
    CHECK(ValidateChapter(bad) != nullptr);
    bad = good; bad.nodes[6].encounter.enemyCount = 1;
    bad.nodes[6].encounter.enemyIds[0] = 0;
    CHECK(ValidateChapter(bad) != nullptr);

    CHECK(ValidateChapter(good) == nullptr);
}

void Test_Adventure_GroupBattle() {
    // 上支路 S02：两只虚弱术士；建局必须得到 1 玩家 + 2 敌人。
    Adventure two = Adventure::Create(0, 12345);
    CHECK(two.IsValid());
    if (!two.IsValid()) return;
    const std::uint8_t firstTwo[2] = {0, 1};
    for (std::uint8_t node : firstTwo) {
        CHECK(two.EnterNode(node).code == RunCode::Ok);
        CHECK(WinCurrentBattle(two, 30, 0));
    }
    CHECK(two.EnterNode(2).code == RunCode::Ok);
    BattleConfig config = two.MakeBattleConfig();
    CHECK(config.playerCount == 1);
    CHECK(config.enemyCount == 2);
    CHECK(config.enemyIds[0] == 4 && config.enemyIds[1] == 4);
    World twoWorld = World::Create(config, two.State().rngState);
    CHECK(twoWorld.IsValid());
    if (twoWorld.IsValid()) {
        CHECK(twoWorld.State().actorCount == 3);
        CHECK(twoWorld.State().enemyCount == 2);
    }

    const RunState before = two.State();
    BattleState final{};
    if (!MakeFinalBattleState(two, Outcome::Victory, 30, final)) return;
    BattleState bad = final;
    bad.actors[kEnemyActorBase + 1].hp = 1;  // 只说胜利但还有一个敌人活着
    CHECK(two.ApplyBattleResult(bad).code == RunCode::InternalError);
    bad = final;
    bad.actors[kEnemyActorBase + 1].enemyId = 1;  // 第二个敌人身份不对
    CHECK(two.ApplyBattleResult(bad).code == RunCode::InternalError);
    bad = final;
    bad.enemyCount = 1;
    bad.actorCount = 2;  // 不能只交一个敌人的结果
    CHECK(two.ApplyBattleResult(bad).code == RunCode::InternalError);
    CHECK(two.State().hp == before.hp);
    CHECK(two.State().currentNode == before.currentNode);
    CHECK(!two.State().nodes[2].cleared);
    CHECK(!two.State().reward.pending);

    CHECK(two.ApplyBattleResult(final).code == RunCode::Ok);
    CHECK(two.State().nodes[2].cleared);
    CHECK(two.State().hp == 30);
    CHECK(two.State().reward.pending);

    // 上支路 S08：三只甲虫；建局必须得到 1 玩家 + 3 敌人并通过四槽。
    Adventure three = Adventure::Create(0, 12345);
    CHECK(three.IsValid());
    if (!three.IsValid()) return;
    const std::uint8_t upToSmallBoss[4] = {0, 1, 2, 5};
    for (std::uint8_t node : upToSmallBoss) {
        CHECK(three.EnterNode(node).code == RunCode::Ok);
        CHECK(WinCurrentBattle(three, 30, 0));
    }
    CHECK(three.EnterNode(6).code == RunCode::Ok);
    CHECK(three.ChooseReward(0).code == RunCode::Ok);
    CHECK(three.EnterNode(7).code == RunCode::Ok);
    CHECK(WinCurrentBattle(three, 30, 0));
    CHECK(three.EnterNode(8).code == RunCode::Ok);
    BattleConfig config3 = three.MakeBattleConfig();
    CHECK(config3.enemyCount == 3);
    CHECK(config3.enemyIds[0] == 5 && config3.enemyIds[1] == 5 && config3.enemyIds[2] == 5);
    World threeWorld = World::Create(config3, three.State().rngState);
    CHECK(threeWorld.IsValid());
    if (threeWorld.IsValid()) {
        CHECK(threeWorld.State().actorCount == 4);
        CHECK(threeWorld.State().enemyCount == 3);
        for (std::uint8_t i = 0; i < 3; ++i) {
            CHECK(threeWorld.State().actors[kEnemyActorBase + i].hp > 0);
        }
    }
    BattleState groupFinal{};
    if (!MakeFinalBattleState(three, Outcome::Victory, 30, groupFinal)) return;
    CHECK(three.ApplyBattleResult(groupFinal).code == RunCode::Ok);
    CHECK(three.State().nodes[8].cleared);
    CHECK(three.State().stats.battlesWon == 6);
}

void Test_Adventure_RestAndRecovery() {
    CHECK(OneSeventhRecovery(70) == 10);
    CHECK(OneSeventhRecovery(69) == 9);
    CHECK(OneSeventhRecovery(14) == 2);
    CHECK(OneSeventhRecovery(7) == 1);
    CHECK(OneSeventhRecovery(6) == 1);
    CHECK(OneSeventhRecovery(1) == 1);
    CHECK(OneSeventhRecovery(0) == 0);

    Adventure adventure = Adventure::Create(0, 12345);
    CHECK(adventure.IsValid());
    if (!adventure.IsValid()) return;
    // S00→S01→S02→S05→S06(宝箱)→S07→S08 之后到 S11 营火。
    const std::uint8_t upToSmallBoss[4] = {0, 1, 2, 5};
    for (std::uint8_t node : upToSmallBoss) {
        CHECK(adventure.EnterNode(node).code == RunCode::Ok);
        CHECK(WinCurrentBattle(adventure, 30, 0));
    }
    CHECK(adventure.EnterNode(6).code == RunCode::Ok);
    CHECK(adventure.ChooseReward(0).code == RunCode::Ok);
    CHECK(adventure.EnterNode(7).code == RunCode::Ok);
    CHECK(WinCurrentBattle(adventure, 30, 0));
    CHECK(adventure.EnterNode(8).code == RunCode::Ok);
    CHECK(WinCurrentBattle(adventure, 30, 0));

    const RunSnapshot beforeRest = adventure.Save();
    CHECK(beforeRest.state.hp == 30);
    CHECK(beforeRest.state.stats.battlesWon == 6);
    CHECK(beforeRest.state.currentNode == 8);
    const std::uint32_t rngBefore = beforeRest.state.rngState;

    RunSnapshot nearFull = beforeRest;
    nearFull.state.hp = 68;
    nearFull.checksum = RunChecksum(nearFull.state);
    Adventure capped;
    CHECK(capped.Load(nearFull));
    CHECK(capped.EnterNode(11).code == RunCode::Ok);
    CHECK(capped.State().hp == 70);  // 68+10 封顶 70

    CHECK(adventure.EnterNode(11).code == RunCode::Ok);
    const RunState& state = adventure.State();
    CHECK(state.currentNode == 11);
    CHECK(state.nodes[11].cleared);
    CHECK(state.hp == 40);  // 30 + floor(70/7)=10，不升级、不删牌
    CHECK(!state.reward.pending);
    CHECK(state.stats.battlesWon == 6);  // 营火不算胜场
    CHECK(state.rngState == rngBefore);
    CHECK(adventure.MakeBattleConfig().enemyCount == 0);
    CHECK(adventure.EnterNode(11).code == RunCode::NodeNotReachable);

    // 营火之后只沿边走到 Boss，配置仍是首领本人。
    CHECK(adventure.EnterNode(12).code == RunCode::Ok);
    BattleConfig config = adventure.MakeBattleConfig();
    CHECK(config.enemyCount == 1);
    CHECK(config.enemyIds[0] == 2);
    CHECK(config.players[0].hp == 40);
}

void Test_Adventure_TreasureDraw() {
    // 用五件合成的未拥有宝箱遗物模拟 K2 扩充：即使 ID 4、5 排在旧三件之后，
    // 无放回随机也必须让它们有机会进入前三个候选（旧“按 ID 取前三”会恒为 0 次）。
    RelicDef relics[6]{};
    for (RelicId id = 1; id <= 5; ++id) {
        relics[id - 1].id = id;
        relics[id - 1].obtain = RelicObtain::Treasure;
    }
    relics[5].id = 0;
    relics[5].obtain = RelicObtain::Initial;
    const RelicId initial[] = {0};

    std::uint16_t seenCount[6]{};
    std::uint32_t rngState = 0x12345678u;
    for (int trial = 0; trial < 400; ++trial) {
        const std::uint32_t before = rngState;
        const RewardChoice reward = DrawTreasureReward(
            relics, 6, initial, 1, rngState);
        CHECK(reward.kind == RewardKind::Relic);
        CHECK(reward.pending);
        CHECK(reward.count == kMaxRewardChoices);
        CHECK(rngState != before);

        bool seen[6]{};
        for (std::uint8_t i = 0; i < reward.count; ++i) {
            const RelicId relic = reward.relics[i];
            CHECK(relic >= 1 && relic <= 5);
            if (relic >= 1 && relic <= 5) {
                CHECK(!seen[relic]);
                seen[relic] = true;
                ++seenCount[relic];
            }
        }
    }
    for (std::uint16_t id = 1; id <= 5; ++id) {
        CHECK(seenCount[id] > 0);
    }
    CHECK(seenCount[4] > 0 && seenCount[5] > 0);

    // 同一 RNG 状态可复现完全相同的候选与后继状态。
    std::uint32_t firstState = 42u;
    std::uint32_t secondState = 42u;
    const RewardChoice first = DrawTreasureReward(
        relics, 6, initial, 1, firstState);
    const RewardChoice second = DrawTreasureReward(
        relics, 6, initial, 1, secondState);
    CHECK(firstState == secondState);
    CHECK(first.count == second.count);
    for (std::uint8_t i = 0; i < first.count; ++i) {
        CHECK(first.relics[i] == second.relics[i]);
    }

    // 已拥有的遗物和初始遗物不进入候选。
    const RelicId owned[] = {0, 2};
    std::uint32_t ownedState = 7u;
    const RewardChoice filtered = DrawTreasureReward(
        relics, 6, owned, 2, ownedState);
    CHECK(filtered.count == kMaxRewardChoices);
    for (std::uint8_t i = 0; i < filtered.count; ++i) {
        CHECK(filtered.relics[i] != 0 && filtered.relics[i] != 2);
    }

    // 只剩一件时抽取函数照常返回一件；EnterNode 会以 InternalError 拒绝，
    // 不把残缺候选当成正常宝箱流程。
    const RelicId almostAll[] = {1, 2, 3, 4};
    std::uint32_t oneState = 9u;
    const RewardChoice one = DrawTreasureReward(
        relics, 6, almostAll, 4, oneState);
    CHECK(one.count == 1 && one.pending);
    CHECK(one.relics[0] == 5);
}

void Test_Adventure_RewardSemantics() {
    Adventure card = Adventure::Create(0, 12345);
    CHECK(card.IsValid());
    if (!card.IsValid()) return;
    CHECK(card.EnterNode(0).code == RunCode::Ok);
    BattleState final{};
    if (!MakeFinalBattleState(card, Outcome::Victory, 30, final)) return;
    CHECK(card.ApplyBattleResult(final).code == RunCode::Ok);
    const RunSnapshot cardSnapshot = card.Save();
    CHECK(cardSnapshot.state.reward.pending);
    CHECK(cardSnapshot.state.reward.kind == RewardKind::Card);

    auto rejectCard = [&](const RunSnapshot& bad) {
        RunSnapshot withChecksum = bad;
        withChecksum.checksum = RunChecksum(withChecksum.state);
        Adventure target = card;
        CHECK(!target.Load(withChecksum));
        CHECK(target.Save().checksum == cardSnapshot.checksum);
    };

    // 牌组恰好 40 张时不能还挂着待选牌奖励；牌张本身都是合法的职业池牌。
    RunSnapshot bad = cardSnapshot;
    const std::uint16_t oldDeckCount = bad.state.deckCount;
    bad.state.deckCount = kMaxDeck;
    for (std::uint16_t i = oldDeckCount; i < kMaxDeck; ++i) {
        bad.state.deck[i] = bad.state.deck[0];
    }
    rejectCard(bad);

    // 正常待选牌必须是三张；只有 1 张或 2 张的残缺快照一律拒绝。
    bad = cardSnapshot;
    bad.state.reward.count = 1;
    rejectCard(bad);
    bad = cardSnapshot;
    bad.state.reward.count = 2;
    rejectCard(bad);

    // count 还没清空就声称 pending=false 也不是合法奖励状态。
    bad = cardSnapshot;
    bad.state.reward.pending = false;
    rejectCard(bad);

    // 宝箱同样必须是三选一，只生出一张候选的快照拒绝。
    Adventure treasure = Adventure::Create(0, 12345);
    CHECK(treasure.IsValid());
    if (!treasure.IsValid()) return;
    const std::uint8_t beforeChest[4] = {0, 1, 2, 5};
    for (std::uint8_t node : beforeChest) {
        CHECK(treasure.EnterNode(node).code == RunCode::Ok);
        CHECK(WinCurrentBattle(treasure, 30, 0));
    }
    CHECK(treasure.EnterNode(6).code == RunCode::Ok);
    const RunSnapshot treasureSnapshot = treasure.Save();
    CHECK(treasureSnapshot.state.reward.pending);
    CHECK(treasureSnapshot.state.reward.kind == RewardKind::Relic);
    CHECK(treasureSnapshot.state.reward.count == kMaxRewardChoices);

    bad = treasureSnapshot;
    bad.state.reward.count = 1;
    bad.checksum = RunChecksum(bad.state);
    Adventure target = treasure;
    CHECK(!target.Load(bad));
    CHECK(target.Save().checksum == treasureSnapshot.checksum);
}

// 实际 Adventure 奖励流程验证新增内容可抽取、领取、存取档并继承。
void Test_Adventure_K2bRewards() {
    int cardSeen[4]{};
    int relicSeen[6]{};
    int relicClaimed[6]{};
    const std::uint8_t beforeChest[] = {0,1,2,5};
    for (std::uint8_t c = 0; c < 4; ++c) {
        for (std::uint32_t seed = 1; seed <= 32; ++seed) {
            Adventure a = Adventure::Create(c, seed);
            CHECK(a.IsValid());
            if (!a.IsValid()) return;
            for (std::uint8_t node : beforeChest) {
                CHECK(a.EnterNode(node).code == RunCode::Ok);
                BattleState final{};
                if (!MakeFinalBattleState(a, Outcome::Victory, 30, final)) return;
                CHECK(a.ApplyBattleResult(final).code == RunCode::Ok);
                const auto reward = a.State().reward;
                CHECK(reward.pending && reward.kind == RewardKind::Card && reward.count == 3);
                std::uint8_t pick = 0;
                for (std::uint8_t i = 0; i < reward.count; ++i) {
                    const CardId id = reward.cards[i];
                    CHECK((id >= c * 8 && id < c * 8 + 8) || id == 32 + c);
                    for (int j = 0; j < i; ++j) CHECK(reward.cards[j] != id);
                    if (id == 32 + c) { ++cardSeen[c]; pick = i; }
                }
                const auto before = a.State().deckCount;
                CHECK(a.ChooseReward(pick).code == RunCode::Ok);
                CHECK(a.State().deckCount == before + 1);
                CHECK(a.State().deck[before] == reward.cards[pick]);
            }
            CHECK(a.EnterNode(6).code == RunCode::Ok);
            const auto reward = a.State().reward;
            CHECK(reward.pending && reward.kind == RewardKind::Relic && reward.count == 3);
            std::uint8_t pick = 0;
            for (std::uint8_t i = 0; i < reward.count; ++i) {
                const RelicId id = reward.relics[i];
                CHECK(id >= 1 && id <= 5);
                if (id >= 1 && id <= 5) ++relicSeen[id];
                for (int j = 0; j < i; ++j) CHECK(reward.relics[j] != id);
                if (id >= 4) pick = i;
            }
            Adventure restored;
            CHECK(restored.Load(a.Save()));
            CHECK(restored.ChooseReward(pick).code == RunCode::Ok);
            if (reward.relics[pick] < 6) ++relicClaimed[reward.relics[pick]];
            CHECK(restored.State().relicCount == 2);
            CHECK(restored.State().relics[1] == reward.relics[pick]);
            CHECK(restored.EnterNode(7).code == RunCode::Ok);
            const auto config = restored.MakeBattleConfig();
            CHECK(config.players[0].relics[1] == reward.relics[pick]);
            CHECK(config.players[0].deckCount == 14);
            for (int j = 0; j < config.players[0].deckCount; ++j)
                CHECK(config.players[0].deck[j] == restored.State().deck[j]);
            CHECK(World::Create(config, restored.State().rngState).IsValid());
        }
    }
    for (int count : cardSeen) CHECK(count > 0);
    for (int id = 1; id <= 5; ++id) CHECK(relicSeen[id] > 0);
    CHECK(relicClaimed[4] > 0 && relicClaimed[5] > 0);
}
