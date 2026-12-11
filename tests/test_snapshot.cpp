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

// 直接调 core 那份校验和（docs/01 §7）：用例不该再抄一遍算法。
// 要造"checksum 对、内容不对"的快照，改完字段后用它重算即可。
std::uint32_t ChecksumOf(const BattleState& state) {
    return SnapshotChecksum(state);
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

// 校验和只折叠有效字段（审阅意见 1）：槽外残留不能影响 checksum。
// 联机是逐字段解码的（docs/01 §14），两端"没用的槽位 + 填充字节"本来就不一样；
// 若按原始字节算，内容完全相同的快照也会被判成坏了，`Load` 直接失败。
void Test_Snapshot_ChecksumIgnoresSlots() {
    const Snapshot original = World::Create(MakeConfig(1), 37).Save();

    Snapshot dirty = original;
    dirty.state.actors[0].hand[kMaxHand - 1] = 14;  // handCount 之外
    dirty.state.actors[0].draw[kMaxDeck - 1] = 21;  // drawCount 之外
    dirty.state.actors[1].energy = 4;               // 第二个玩家槽没启用
    dirty.state.actors[kMaxActors - 1].hp = 7;      // 最后一个槽没人用

    CHECK(ChecksumOf(dirty.state) == original.checksum);

    World world;
    CHECK(world.Load(dirty));
    CHECK(world.IsValid());
}
