// test_snapshot.cpp —— 快照往返与 Load 校验（A 的用例）
//
// 契约来源：docs/01 §7（Snapshot / Load）、§3.5（四条不变量）。
// Load 的规矩：版本、checksum、数量、内容引用全判过才赋值；失败不改原状态。

#include <cstddef>
#include <cstring>

#include "core/Core.h"

#include "TestRunner.h"

namespace {

using namespace core;

BattleConfig MakeConfig(std::uint8_t playerCount, std::uint16_t enemyId = 0) {
    BattleConfig cfg{};
    cfg.playerCount = playerCount;
    cfg.enemyCount = 1;
    cfg.enemyIds[0] = enemyId;

    for (std::uint8_t i = 0; i < playerCount; ++i) {
        cfg.players[i].characterId = i;
        cfg.players[i].hp = 0;  // 0 = 用角色表 maxHp
        const CharacterDef& def = kCharacters[i];
        cfg.players[i].deckCount = def.starterCount;
        for (std::uint8_t k = 0; k < def.starterCount; ++k) {
            cfg.players[i].deck[k] = def.starterDeck[k];
        }
    }
    return cfg;
}

// 和 World::Save 同口径的 FNV-1a 32（docs/01 §7）。
// 用例自己算一遍，才能构造"checksum 对、内容不对"的快照；算法改了这里要一起改。
std::uint32_t ChecksumOf(const BattleState& state) {
    const auto* bytes = reinterpret_cast<const unsigned char*>(&state);
    std::uint32_t hash = 2166136261u;
    for (std::size_t i = 0; i < sizeof(BattleState); ++i) {
        hash ^= bytes[i];
        hash *= 16777619u;
    }
    return hash;
}

bool SameState(const BattleState& left, const BattleState& right) {
    return std::memcmp(&left, &right, sizeof(BattleState)) == 0;
}

Snapshot WithRecomputedChecksum(Snapshot snapshot) {
    snapshot.checksum = ChecksumOf(snapshot.state);
    return snapshot;
}

}  // namespace

// Save → Load 往返：状态逐字节一致，checksum 不变。
void Test_Snapshot_Roundtrip() {
    const World source = World::Create(MakeConfig(2), 31);
    CHECK(source.IsValid());

    const Snapshot snapshot = source.Save();
    CHECK(snapshot.version == kSnapshotVersion);
    CHECK(snapshot.checksum != 0);

    World restored;
    CHECK(restored.Load(snapshot));
    CHECK(restored.IsValid());
    CHECK(SameState(restored.State(), source.State()));
    CHECK(restored.Save().checksum == snapshot.checksum);
}

// 版本不匹配直接拒绝，不能"尽力解析"（docs/01 §13.4）。
void Test_Snapshot_RejectsVersion() {
    Snapshot snapshot = World::Create(MakeConfig(1), 32).Save();
    snapshot.version = kSnapshotVersion + 1;

    World world;
    CHECK(!world.Load(snapshot));
    CHECK(!world.IsValid());
    CHECK(world.State().actorCount == 0);
}

// 包坏了（内容与 checksum 不一致）就丢弃（docs/01 §13）。
void Test_Snapshot_RejectsChecksum() {
    Snapshot snapshot = World::Create(MakeConfig(1), 33).Save();
    snapshot.state.actors[0].hp = static_cast<std::int16_t>(snapshot.state.actors[0].hp - 1);

    World world;
    CHECK(!world.Load(snapshot));
    CHECK(!world.IsValid());
}

// checksum 对但内容引用不存在：同样拒绝（角色表只有 4 个）。
void Test_Snapshot_RejectsBadContent() {
    Snapshot snapshot = World::Create(MakeConfig(1), 34).Save();
    snapshot.state.actors[0].characterId = 9;

    World world;
    CHECK(!world.Load(WithRecomputedChecksum(snapshot)));
    CHECK(!world.IsValid());
}

// 不变量：hp <= 0 的角色 handCount 必须为 0（docs/01 §3.5 第 3 条）。
void Test_Snapshot_RejectsDeadHand() {
    Snapshot snapshot = World::Create(MakeConfig(1), 35).Save();
    snapshot.state.actors[0].hp = 0;
    snapshot.state.actors[0].handCount = 3;

    World world;
    CHECK(!world.Load(WithRecomputedChecksum(snapshot)));
}

// Load 失败不改原状态（docs/01 §7）。
void Test_Snapshot_FailedLoadKeepsState() {
    World world = World::Create(MakeConfig(1), 36);
    const BattleState before = world.State();

    Snapshot broken = world.Save();
    broken.checksum += 1;
    CHECK(!world.Load(broken));
    CHECK(SameState(before, world.State()));
    CHECK(world.IsValid());
}
