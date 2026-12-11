// test_effects.cpp —— 出牌结算（A 的用例）
//
// 覆盖 EffectResolver 里不走伤害八步的几类效果：护盾、能量、治疗、上状态。
// 伤害走 DamageResolver（八步），用例在 test_damage。
//
// 手牌用 tests::GiveHandCard 摆出来，不依赖 DeckOps::Draw 是否已实现；
// 出牌后进弃牌堆那一步要 DeckOps::DiscardCard，等它落地再补断言。

#include "core/Core.h"

#include "TestHelpers.h"
#include "TestRunner.h"

using core::kEnemyActorBase;
using core::StatusId;
using core::StepCode;

namespace {

using namespace tests;

core::Command PlayCard(core::ActorId actor, std::uint8_t handIndex, core::ActorId target) {
    core::Command cmd{};
    cmd.verb = core::Verb::PlayCard;
    cmd.actor = actor;
    cmd.handIndex = handIndex;
    cmd.target = target;
    return cmd;
}

}  // namespace

// 守卫的「防御」：1 费，护盾 = 攻击力 6 × 150% = 9，加上回合开始的 +3。
void Test_Effect_Shield() {
    const core::World world = CraftWorld(MakeConfig(1, 0, 3 /*守卫*/), 51,
                                         [](core::BattleState& state) { GiveHandCard(state, 0, 24); });
    CHECK(world.State().actors[0].shield == 3);
    CHECK(world.State().actors[0].energy == 3);

    core::World playing = world;
    CHECK(playing.Step(PlayCard(0, 0, core::kNoActor)).code == StepCode::Ok);
    CHECK(playing.State().actors[0].shield == 12);
    CHECK(playing.State().actors[0].energy == 2);
}

// 蓄能：1 费 +2 能量 → 3 - 1 + 2 = 4。
void Test_Effect_Energy() {
    const core::World world = CraftWorld(MakeConfig(1), 52,
                                         [](core::BattleState& state) { GiveHandCard(state, 0, 5); });

    core::World playing = world;
    CHECK(playing.Step(PlayCard(0, 0, core::kNoActor)).code == StepCode::Ok);
    CHECK(playing.State().actors[0].energy == 4);
}

// 修女的毒击：1 费，给目标上 2 层中毒（伤害那半要等 DamageResolver）。
void Test_Effect_Poison() {
    const core::World world = CraftWorld(MakeConfig(1, 0, 2 /*修女*/), 53,
                                         [](core::BattleState& state) { GiveHandCard(state, 0, 20); });

    core::World playing = world;
    CHECK(playing.Step(PlayCard(0, 0, kEnemyActorBase)).code == StepCode::Ok);

    const core::BattleState& after = playing.State();
    CHECK(Layers(after.actors[kEnemyActorBase], StatusId::Poison) == 2);
    CHECK(after.actors[0].energy == 2);
}

// 治疗：血量低于 50% 才生效，卡面 6 + 修女 healBonus 2 = 8。
void Test_Effect_HealBelowHalf() {
    const core::World world = CraftWorld(MakeConfig(1, 0, 2 /*修女*/), 54, [](core::BattleState& state) {
        state.actors[0].hp = static_cast<std::int16_t>(state.actors[0].maxHp / 4);
        GiveHandCard(state, 0, 16);
    });
    const std::int16_t hpBefore = world.State().actors[0].hp;

    core::World playing = world;
    CHECK(playing.Step(PlayCard(0, 0, 0 /*自己*/)).code == StepCode::Ok);
    CHECK(playing.State().actors[0].hp == static_cast<std::int16_t>(hpBefore + 8));
    CHECK(playing.State().actors[0].energy == 2);
}

// 满血时治疗不生效：血不变，能量照扣（牌已经打出去了）。
void Test_Effect_HealIgnoredAtFullHp() {
    const core::World world = CraftWorld(MakeConfig(1, 0, 2 /*修女*/), 55,
                                         [](core::BattleState& state) { GiveHandCard(state, 0, 16); });
    const std::int16_t hpBefore = world.State().actors[0].hp;
    CHECK(hpBefore == world.State().actors[0].maxHp);

    core::World playing = world;
    CHECK(playing.Step(PlayCard(0, 0, 0)).code == StepCode::Ok);
    CHECK(playing.State().actors[0].hp == hpBefore);
    CHECK(playing.State().actors[0].energy == 2);
}

// --- 支援预览（卡面只给己方看这些数，与结算共用同一段计算） ----------------

// 治疗预览：血量低于 50% 时是 6 + 修女 healBonus 2 = 8。
void Test_Preview_Heal() {
    const core::World world = CraftWorld(MakeConfig(1, 0, 2 /*修女*/), 56, [](core::BattleState& state) {
        state.actors[0].hp = static_cast<std::int16_t>(state.actors[0].maxHp / 4);
    });
    const core::SupportPreview preview = world.PreviewSupport(0, 16, 0, 0);
    CHECK(preview.valid);
    CHECK(preview.heal == 8);
    CHECK(preview.shield == 0);
}

// 满血时治疗预览为"没有可生效的支援"。
void Test_Preview_HealIgnoredAtFullHp() {
    const core::World world = CraftWorld(MakeConfig(1, 0, 2 /*修女*/), 57, [](core::BattleState&) {});
    const core::SupportPreview preview = world.PreviewSupport(0, 16, 0, 0);
    CHECK(!preview.valid);
    CHECK(preview.heal == 0);
}

// 护盾预览：守卫攻击力 6 × 150% = 9。
void Test_Preview_Shield() {
    const core::World world = CraftWorld(MakeConfig(1, 0, 3 /*守卫*/), 58, [](core::BattleState&) {});
    const core::SupportPreview preview = world.PreviewSupport(0, 24, core::kNoActor, 0);
    CHECK(preview.valid);
    CHECK(preview.shield == 9);
}

// 能量预览：蓄能 +2。
void Test_Preview_Energy() {
    const core::World world = CraftWorld(MakeConfig(1), 59, [](core::BattleState&) {});
    const core::SupportPreview preview = world.PreviewSupport(0, 5, core::kNoActor, 0);
    CHECK(preview.valid);
    CHECK(preview.energy == 2);
}

// 抽牌预览：抽 2 张（手牌空、牌堆 10 张，不会撞上限）。
void Test_Preview_Draw() {
    const core::World world = CraftWorld(MakeConfig(1), 60, [](core::BattleState&) {});
    const core::SupportPreview preview = world.PreviewSupport(0, 6, core::kNoActor, 0);
    CHECK(preview.valid);
    CHECK(preview.draw == 2);
}

// 纯伤害牌没有支援可预览。
void Test_Preview_DamageCardNotSupport() {
    const core::World world = CraftWorld(MakeConfig(1), 61, [](core::BattleState&) {});
    const core::SupportPreview preview = world.PreviewSupport(0, 0, kEnemyActorBase, 0);
    CHECK(!preview.valid);
}

