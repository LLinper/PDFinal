// TestHelpers.h —— 用例公用的建局与"造局面"工具（A 维护）
//
// 造局面手法：Create → Save → 改状态 → 重算 checksum → Load。
// 好处是手牌 / 状态层数不用等 DeckOps::Draw 落地就能摆出来，
// 出牌与结算的用例因此可以写在实现之前。
#pragma once

#include <cstddef>
#include <cstring>

#include "core/Core.h"

#include "TestRunner.h"

namespace tests {

// 1～2 名玩家 + 1 个敌人的最小战斗。牌组取角色表 starterDeck，不带遗物。
inline core::BattleConfig MakeConfig(std::uint8_t playerCount, std::uint16_t enemyId = 0,
                                     std::uint8_t firstCharacter = 0) {
    core::BattleConfig cfg{};
    cfg.playerCount = playerCount;
    cfg.enemyCount = 1;
    cfg.enemyIds[0] = enemyId;

    for (std::uint8_t i = 0; i < playerCount; ++i) {
        const std::uint8_t cid = static_cast<std::uint8_t>(firstCharacter + i);
        cfg.players[i].characterId = cid;
        cfg.players[i].hp = 0;  // 0 = 用角色表 maxHp
        if (cid < core::kCharacterCount) {
            const core::CharacterDef& def = core::kCharacters[cid];
            cfg.players[i].deckCount = def.starterCount;
            for (std::uint8_t k = 0; k < def.starterCount; ++k) {
                cfg.players[i].deck[k] = def.starterDeck[k];
            }
        }
    }
    return cfg;
}

// 「只看玩家自己回合结束结算」用两人局：EndTurn(0) 只把操作权交给 1 号玩家，
// 推不到敌人回合，所以"掉多少血 / 回多少血"这种绝对值断言不会被敌人出手污染。
// 只摆状态、断事件、要看出手顺序的用例，用它是正解；要断言敌人回合的仍用 MakeConfig(1)。
inline core::BattleConfig MakeTwoPlayerConfig(std::uint16_t enemyId = 0) {
    return MakeConfig(2, enemyId);
}

// 快照校验和：直接调 core 里那一份（docs/01 §7）。
// 别在这里再写一遍算法——审阅意见 1 就是"两端各算一遍、算法还不一样"的风险。
inline std::uint32_t ChecksumOf(const core::BattleState& state) {
    return core::SnapshotChecksum(state);
}

// 逐字节比较：只适合比较"同一份拷贝"，别拿它判断两局是否等价——
// `BattleState` 有填充字节，Release 下两边填充可能不同，memcmp 会假红（docs/01 §7 要折叠校验和）。
inline bool SameState(const core::BattleState& left, const core::BattleState& right) {
    return std::memcmp(&left, &right, sizeof(core::BattleState)) == 0;
}

using StateMutator = void (*)(core::BattleState&);

// Create → Save → 改 → 重算 checksum → Load。造局失败会让后面全变成假绿，
// 所以这条 CHECK 必须留在里面。
inline core::World CraftWorld(const core::BattleConfig& cfg, std::uint32_t seed,
                              StateMutator mutate) {
    const core::World created = core::World::Create(cfg, seed);
    core::Snapshot snapshot = created.Save();
    mutate(snapshot.state);
    snapshot.checksum = ChecksumOf(snapshot.state);

    core::World world;
    CHECK(world.Load(snapshot));
    return world;
}

// 手里塞一张牌：从抽牌堆拿一张出来，保持 hand + draw + discard 的总数不变。
inline void GiveHandCard(core::BattleState& state, std::uint8_t player, core::CardId card,
                         std::uint8_t slot = 0) {
    core::ActorState& actor = state.actors[player];
    actor.hand[slot] = card;
    actor.handCount = static_cast<std::uint8_t>(slot + 1);
    if (actor.drawCount > 0) {
        --actor.drawCount;
    }
}

inline void SetStatus(core::ActorState& actor, core::StatusId id, std::int16_t layers) {
    actor.status[static_cast<std::uint8_t>(id)].layers = layers;
}

// 造"已倒下"的局面：手牌必须清空（docs/01 §3.5 第 3 条），否则快照过不了 Load 校验。
// 和 DownActor 同一口径：手牌进弃牌堆、标记已结束回合、血量归 0。
// 注意：`Create` 真抽牌之后，"只把 hp 设成 0"的造局已经不合法了。
inline void KillPlayer(core::BattleState& state, std::uint8_t player) {
    core::ActorState& actor = state.actors[player];
    for (std::uint8_t i = 0; i < actor.handCount; ++i) {
        actor.discard[actor.discardCount] = actor.hand[i];
        ++actor.discardCount;
    }
    actor.handCount = 0;
    actor.hp = 0;
    actor.hasEndedTurn = true;
}

inline std::int16_t Layers(const core::ActorState& actor, core::StatusId id) {
    return actor.status[static_cast<std::uint8_t>(id)].layers;
}

}  // namespace tests
