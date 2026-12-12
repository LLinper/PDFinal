#include "core/Core.h"
#include "TestHelpers.h"
#include "TestRunner.h"

using namespace core;
using namespace tests;

// DamageResolver 伤害计算测试
void Test_Damage_Placeholder() {

    // 1. 战士普通物理攻击：8 + 2 = 10
    const World world = World::Create(MakeConfig(1, 0, 0), 101);

    const CardFace face = world.CardFaceDamage(0, 0);
    const DamagePreview preview =
        world.PreviewDamage(0, 0, kEnemyActorBase);

    CHECK(face.base == 8);
    CHECK(face.bonus == 2);
    CHECK(preview.valid);
    CHECK(preview.total == 10);
    CHECK(preview.shieldAbsorbed == 0);
    CHECK(preview.hpLost == 10);
    CHECK(!preview.lethal);

    // 2. 战士倍率攻击：8 × 80% + 2 = 8
    const CardFace scaled = world.CardFaceDamage(0, 4);

    CHECK(scaled.base == 6);
    CHECK(scaled.bonus == 2);

    const DamagePreview scaledPreview =
        world.PreviewDamage(0, 4, kEnemyActorBase);

    CHECK(scaledPreview.total == 8);

    // 3. 法师法术攻击：10 + 2 = 12
    const World mage = World::Create(MakeConfig(1, 0, 1), 102);

    const CardFace magicFace = mage.CardFaceDamage(0, 8);

    CHECK(magicFace.base == 10);
    CHECK(magicFace.bonus == 2);

    const DamagePreview magicPreview =
        mage.PreviewDamage(0, 8, kEnemyActorBase);

    CHECK(magicPreview.total == 12);

    // 4. Passive 遗物加伤：角色 +2，遗物 +2
    BattleConfig passiveConfig = MakeConfig(1, 0, 0);
    passiveConfig.players[0].relics[0] = 0;
    passiveConfig.players[0].relicCount = 1;

    const World passiveWorld =
        World::Create(passiveConfig, 103);

    const CardFace passiveFace =
        passiveWorld.CardFaceDamage(0, 0);

    CHECK(passiveFace.base == 8);
    CHECK(passiveFace.bonus == 4);

    const DamagePreview passivePreview =
        passiveWorld.PreviewDamage(0, 0, kEnemyActorBase);

    CHECK(passivePreview.total == 12);

    // 5. 非 Passive 遗物不参与加伤
    BattleConfig normalConfig = MakeConfig(1, 0, 0);
    normalConfig.players[0].relics[0] = 2;
    normalConfig.players[0].relicCount = 1;

    const World normalWorld =
        World::Create(normalConfig, 104);

    const CardFace normalFace =
        normalWorld.CardFaceDamage(0, 0);

    CHECK(normalFace.base == 8);
    CHECK(normalFace.bonus == 2);

    // 6. 护盾部分吸收：10 点伤害，5 点护盾
    const World shieldWorld = CraftWorld(
        MakeConfig(1, 0, 0), 105,
        [](BattleState& state) {
            state.actors[kEnemyActorBase].shield = 5;
        });

    const DamagePreview shieldPreview =
        shieldWorld.PreviewDamage(0, 0, kEnemyActorBase);

    CHECK(shieldPreview.total == 10);
    CHECK(shieldPreview.shieldAbsorbed == 5);
    CHECK(shieldPreview.hpLost == 5);

    // 7. 护盾完全吸收：10 点伤害，20 点护盾
    const World fullShieldWorld = CraftWorld(
        MakeConfig(1, 0, 0), 106,
        [](BattleState& state) {
            state.actors[kEnemyActorBase].shield = 20;
        });

    const DamagePreview fullShieldPreview =
        fullShieldWorld.PreviewDamage(0, 0, kEnemyActorBase);

    CHECK(fullShieldPreview.shieldAbsorbed == 10);
    CHECK(fullShieldPreview.hpLost == 0);
    CHECK(!fullShieldPreview.lethal);

    // 8. 脆弱放大：10 × 150% = 15
    const World vulnerableWorld = CraftWorld(
        MakeConfig(1, 0, 0), 107,
        [](BattleState& state) {
            SetStatus(state.actors[kEnemyActorBase],
                      StatusId::Vulnerable, 1);
        });

    const DamagePreview vulnerablePreview =
        vulnerableWorld.PreviewDamage(0, 0, kEnemyActorBase);

    CHECK(vulnerablePreview.total == 15);
    CHECK(vulnerablePreview.hpLost == 15);

    // 9. 致死伤害：目标剩余 5 点血
    const World lethalWorld = CraftWorld(
        MakeConfig(1, 0, 0), 108,
        [](BattleState& state) {
            state.actors[kEnemyActorBase].hp = 5;
        });

    const DamagePreview lethalPreview =
        lethalWorld.PreviewDamage(0, 0, kEnemyActorBase);

    CHECK(lethalPreview.hpLost == 5);
    CHECK(lethalPreview.lethal);

    // 10. 非伤害牌不能产生有效伤害预览
    CHECK(!world.PreviewDamage(
        0, 24, kEnemyActorBase).valid);

    // 11. 目标已经死亡，不能预览伤害
    const World deadTargetWorld = CraftWorld(
        MakeConfig(1, 0, 0), 109,
        [](BattleState& state) {
            state.actors[kEnemyActorBase].hp = 0;
        });

    CHECK(!deadTargetWorld.PreviewDamage(
        0, 0, kEnemyActorBase).valid);

    // 12. 攻击者已经死亡，不能预览伤害
    const World deadAttackerWorld = CraftWorld(
        MakeConfig(1, 0, 0), 110,
        [](BattleState& state) {
            state.actors[0].hp = 0;
        });

    CHECK(!deadAttackerWorld.PreviewDamage(
        0, 0, kEnemyActorBase).valid);

    // 13. 不能攻击同阵营目标
    const World twoPlayerWorld =
        World::Create(MakeConfig(2, 0, 0), 111);

    CHECK(!twoPlayerWorld.PreviewDamage(
        0, 0, 1).valid);

    // 14. 预览不能修改战斗状态
    const BattleState before = world.State();

    const DamagePreview purePreview =
        world.PreviewDamage(0, 0, kEnemyActorBase);

    CHECK(purePreview.valid);
    CHECK(SameState(before, world.State()));

        // 15. 余烬固定伤害：不受角色加伤、遗物加伤和脆弱影响
    const World emberWorld = CraftWorld(
        MakeConfig(1, 0, 0), 112,
        [](BattleState& state) {
            // 装备战意和余烬
            state.actors[0].relics[0] = 0;
            state.actors[0].relics[1] = 3;
            state.actors[0].relicCount = 2;

            // 设置敌人两层脆弱，回合结束先消耗一层
            SetStatus(
                state.actors[kEnemyActorBase],
                StatusId::Vulnerable, 2
            );
        });

    const std::int16_t enemyHpBefore =
        emberWorld.State().actors[kEnemyActorBase].hp;

    World emberPlaying = emberWorld;

    Command endTurn{};
    endTurn.verb = Verb::EndTurn;
    endTurn.actor = 0;

    const StepResult emberResult = emberPlaying.Step(endTurn);

    CHECK(emberResult.code == StepCode::Ok);

    // 检查余烬造成的伤害事件
    bool foundEmberDamage = false;

    for (std::uint16_t i = 0; i < emberResult.eventCount; ++i) {
        const Event& event = emberResult.events[i];

        if (event.type == EventType::Damage &&
            event.source == 0 &&
            event.target == kEnemyActorBase) {

            foundEmberDamage = true;

            CHECK(event.amount == 3);
            CHECK(event.amountBase == 3);
            CHECK(event.amountBonus == 0);
            CHECK(event.amountAmp == 0);
        }
    }

    CHECK(foundEmberDamage);

    // 检查敌人实际损失的生命值
    CHECK(
        emberPlaying.State().actors[kEnemyActorBase].hp
        == enemyHpBefore - 3
    );
}