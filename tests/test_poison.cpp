// test_poison.cpp —— 中毒 / 脆弱 / Regen 的结算（A 的用例）
//
// 规则来源：docs/02 §2.3（中毒：宿主自己的回合结束、每层 2 点、护盾可挡、
// 脆弱不放大、不吸血）、§2.4（脆弱取最大值且回合结束 −1；Regen 血量 < 50% 时
// 消耗 1 层回 3 点）。

#include "core/Core.h"

#include "TestHelpers.h"
#include "TestRunner.h"

using core::kEnemyActorBase;
using core::Phase;
using core::StatusId;
using core::StepCode;

namespace {

using namespace tests;

core::Command EndTurn(core::ActorId actor) {
    core::Command cmd{};
    cmd.verb = core::Verb::EndTurn;
    cmd.actor = actor;
    return cmd;
}

}  // namespace

// 敌人身上的中毒在敌人回合结算：3 层 → 掉 6 点，层数变 2。
void Test_Poison_TickAtEnemyTurn() {
    const core::World world = CraftWorld(MakeConfig(1), 41, [](core::BattleState& state) {
        SetStatus(state.actors[kEnemyActorBase], StatusId::Poison, 3);
    });
    const std::int16_t hpBefore = world.State().actors[kEnemyActorBase].hp;
    CHECK(hpBefore > 6);

    core::World playing = world;
    CHECK(playing.Step(EndTurn(0)).code == StepCode::Ok);

    const core::BattleState& after = playing.State();
    CHECK(after.actors[kEnemyActorBase].hp == static_cast<std::int16_t>(hpBefore - 6));
    CHECK(Layers(after.actors[kEnemyActorBase], StatusId::Poison) == 2);
}

// 中毒可以被护盾完全吸收：玩家 2 层（4 点）+ 5 盾 → 血不掉。
// （下一轮开盘会清盾，所以只断言血量与层数，不断言剩下的盾。）
void Test_Poison_ShieldAbsorbs() {
    const core::World world = CraftWorld(MakeConfig(1), 42, [](core::BattleState& state) {
        SetStatus(state.actors[0], StatusId::Poison, 2);
        state.actors[0].shield = 5;
    });
    const std::int16_t hpBefore = world.State().actors[0].hp;

    core::World playing = world;
    CHECK(playing.Step(EndTurn(0)).code == StepCode::Ok);

    const core::BattleState& after = playing.State();
    CHECK(after.actors[0].hp == hpBefore);
    CHECK(Layers(after.actors[0], StatusId::Poison) == 1);
}

// 脆弱不放大中毒：2 层 = 4 点，不是 6 点；同时脆弱自己回合结束 −1。
void Test_Poison_VulnerableNoAmplification() {
    const core::World world = CraftWorld(MakeConfig(1), 43, [](core::BattleState& state) {
        SetStatus(state.actors[0], StatusId::Poison, 2);
        SetStatus(state.actors[0], StatusId::Vulnerable, 5);
    });
    const std::int16_t hpBefore = world.State().actors[0].hp;

    core::World playing = world;
    CHECK(playing.Step(EndTurn(0)).code == StepCode::Ok);

    const core::BattleState& after = playing.State();
    CHECK(after.actors[0].hp == static_cast<std::int16_t>(hpBefore - 4));
    CHECK(Layers(after.actors[0], StatusId::Vulnerable) == 4);
}

// Regen：血量低于 50% 时消耗 1 层回 3 点。
void Test_Poison_RegenHealsBelowHalf() {
    const core::World world = CraftWorld(MakeConfig(1), 44, [](core::BattleState& state) {
        core::ActorState& player = state.actors[0];
        player.hp = static_cast<std::int16_t>(player.maxHp / 4);
        SetStatus(player, StatusId::Regen, 1);
    });
    const std::int16_t hpBefore = world.State().actors[0].hp;

    core::World playing = world;
    CHECK(playing.Step(EndTurn(0)).code == StepCode::Ok);

    const core::BattleState& after = playing.State();
    CHECK(after.actors[0].hp == static_cast<std::int16_t>(hpBefore + 3));
    CHECK(Layers(after.actors[0], StatusId::Regen) == 0);
}

// Regen 在血量 >= 50% 时不触发，层数留着。
void Test_Poison_RegenWaitsAboveHalf() {
    const core::World world = CraftWorld(MakeConfig(1), 45, [](core::BattleState& state) {
        SetStatus(state.actors[0], StatusId::Regen, 2);
    });
    const std::int16_t hpBefore = world.State().actors[0].hp;

    core::World playing = world;
    CHECK(playing.Step(EndTurn(0)).code == StepCode::Ok);

    const core::BattleState& after = playing.State();
    CHECK(after.actors[0].hp == hpBefore);
    CHECK(Layers(after.actors[0], StatusId::Regen) == 2);
}

// 中毒把自己毒死：立刻失败，且倒下的人不再结算 Regen / 遗物 / 弃牌之后的东西。
void Test_Poison_PlayerDiesFromPoison() {
    const core::World world = CraftWorld(MakeConfig(1), 46, [](core::BattleState& state) {
        core::ActorState& player = state.actors[0];
        player.hp = 3;
        SetStatus(player, StatusId::Poison, 2);   // 4 点 > 3 血
        SetStatus(player, StatusId::Regen, 1);    // 死了就不该触发
    });

    core::World playing = world;
    CHECK(playing.Step(EndTurn(0)).code == StepCode::Ok);

    const core::BattleState& after = playing.State();
    CHECK(after.actors[0].hp == 0);
    CHECK(after.outcome == core::Outcome::Defeat);
    CHECK(after.phase == Phase::BattleOver);
    CHECK(Layers(after.actors[0], StatusId::Regen) == 1);  // 没有被消耗
}
