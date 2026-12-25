// test_effects.cpp —— 出牌结算（A 的用例）
//
// 覆盖 EffectResolver 里不走伤害八步的几类效果：护盾、能量、治疗、上状态。
// 伤害走 DamageResolver（八步），用例在 test_damage。
//
// 手牌用 tests::GiveHandCard 摆出来，不依赖 DeckOps::Draw 是否已实现；
// 出牌后进弃牌堆那一步要 DeckOps::DiscardCard，等它落地再补断言。

#include "core/Core.h"
#include <initializer_list>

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

core::Command EndTurn(core::ActorId actor) {
    core::Command cmd{};
    cmd.verb = core::Verb::EndTurn;
    cmd.actor = actor;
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

// 「磨刀」的 Step 级结算：1 费抽 2 张，和预览的 draw == 2 对得上。
// GiveHandCard 把 0 号槽摆成这张牌，手牌数为 1（其余槽是上一局的残留，不入有效区）；
// 出牌时这张牌还在手牌里（最后才进弃牌堆），抽 2 后再弃掉它：1 - 1 + 2 = 2 张，能量 3 - 1 = 2。
void Test_Effect_DrawCard() {
    const core::World world = CraftWorld(MakeConfig(1), 70,
                                         [](core::BattleState& state) { GiveHandCard(state, 0, 6); });
    CHECK(world.State().actors[0].handCount == 1);
    CHECK(world.State().actors[0].energy == 3);

    const core::SupportPreview preview = world.PreviewSupport(0, 6, core::kNoActor, 0);
    CHECK(preview.valid);
    CHECK(preview.draw == 2);

    core::World playing = world;
    const core::StepResult result = playing.Step(PlayCard(0, 0, core::kNoActor));
    CHECK(result.code == StepCode::Ok);

    const core::ActorState& after = playing.State().actors[0];
    CHECK(after.handCount == 2);
    CHECK(after.energy == 2);

    bool playedToDiscard = false;
    std::uint8_t drawnToHand = 0;
    for (std::uint16_t i = 0; i < result.eventCount; ++i) {
        const core::Event& event = result.events[i];
        if (event.type != core::EventType::CardMoved || event.target != 0) {
            continue;
        }
        if (event.movedToDiscard) {
            if (event.card == 6) {
                playedToDiscard = true;
            }
        } else {
            ++drawnToHand;
        }
    }
    CHECK(playedToDiscard);
    CHECK(drawnToHand == 2);
}

// 纯伤害牌没有支援可预览。
void Test_Preview_DamageCardNotSupport() {
    const core::World world = CraftWorld(MakeConfig(1), 61, [](core::BattleState&) {});
    const core::SupportPreview preview = world.PreviewSupport(0, 0, kEnemyActorBase, 0);
    CHECK(!preview.valid);
}

// --- 卡面与伤害预览（和 Step 里的结算共用 DamageResolver::Compute） ----------
// 这几条在伤害八步实现之前是红的：Compute 返回 valid = false，
// 预览与卡面都给 0。不是用例写错。

// 战士「打击」：100% 物攻 = 8，角色自带加伤 +2。
void Test_CardFace_Strike() {
    const core::World world = core::World::Create(MakeConfig(1, 0, 0), 62);
    const core::CardFace face = world.CardFaceDamage(0, 0);
    CHECK(face.base == 8);
    CHECK(face.bonus == 2);
}

// 战士「血袭」：80% 物攻 → 8 × 80 / 100 = 6，加伤同样是 +2。
void Test_CardFace_ScaledByPct() {
    const core::World world = core::World::Create(MakeConfig(1, 0, 0), 63);
    const core::CardFace face = world.CardFaceDamage(0, 4);
    CHECK(face.base == 6);
    CHECK(face.bonus == 2);
}

// 非伤害牌没有卡面数字。
void Test_CardFace_NotDamageCard() {
    const core::World world = core::World::Create(MakeConfig(1, 0, 3 /*守卫*/), 64);
    const core::CardFace face = world.CardFaceDamage(0, 24);
    CHECK(face.base == 0);
    CHECK(face.bonus == 0);
}

// 打击打无盾敌人：8 + 2 = 10 全落在血上，打不倒 46 血的山贼。
void Test_DamagePreview_Basic() {
    const core::World world = core::World::Create(MakeConfig(1, 0, 0), 65);
    const core::DamagePreview preview = world.PreviewDamage(0, 0, kEnemyActorBase);
    CHECK(preview.valid);
    CHECK(preview.total == 10);
    CHECK(preview.shieldAbsorbed == 0);
    CHECK(preview.hpLost == 10);
    CHECK(!preview.lethal);

    // 用同一张牌和同一个目标做对照，唯一变化是施放者付不起费用。
    // 前面的正向断言也防止 DamageResolver 的空实现让负向断言假绿。
    core::Snapshot snapshot = world.Save();
    snapshot.state.actors[0].energy = 0;
    snapshot.checksum = core::SnapshotChecksum(snapshot.state);
    core::World unaffordable;
    CHECK(unaffordable.Load(snapshot));
    CHECK(!unaffordable.PreviewDamage(0, 0, kEnemyActorBase).valid);
}

// 敌人 5 盾：10 点里 5 点被盾吃掉，血只掉 5。
void Test_DamagePreview_Shield() {
    const core::World world = CraftWorld(MakeConfig(1, 0, 0), 66, [](core::BattleState& state) {
        state.actors[kEnemyActorBase].shield = 5;
    });
    const core::DamagePreview preview = world.PreviewDamage(0, 0, kEnemyActorBase);
    CHECK(preview.valid);
    CHECK(preview.total == 10);
    CHECK(preview.shieldAbsorbed == 5);
    CHECK(preview.hpLost == 5);
}

// 目标有脆弱：10 × 150% = 15。
void Test_DamagePreview_Vulnerable() {
    const core::World world = CraftWorld(MakeConfig(1, 0, 0), 67, [](core::BattleState& state) {
        SetStatus(state.actors[kEnemyActorBase], StatusId::Vulnerable, 1);
    });
    const core::DamagePreview preview = world.PreviewDamage(0, 0, kEnemyActorBase);
    CHECK(preview.valid);
    CHECK(preview.total == 15);
    CHECK(preview.hpLost == 15);
}

// 目标血只剩下 5：这一下会打倒它。
void Test_DamagePreview_Lethal() {
    const core::World world = CraftWorld(MakeConfig(1, 0, 0), 68, [](core::BattleState& state) {
        state.actors[kEnemyActorBase].hp = 5;
    });
    const core::DamagePreview preview = world.PreviewDamage(0, 0, kEnemyActorBase);
    CHECK(preview.valid);
    CHECK(preview.hpLost == 5);
    CHECK(preview.lethal);
}

// valid = false 的其余情况：同阵营、不是伤害牌、目标不存在。
void Test_DamagePreview_InvalidCases() {
    const core::World world = core::World::Create(MakeConfig(1, 0, 0), 69);
    CHECK(!world.PreviewDamage(0, 0, 0).valid);                 // 打自己
    CHECK(!world.PreviewDamage(0, 24, kEnemyActorBase).valid);  // 防御牌
    CHECK(!world.PreviewDamage(0, 0, 9).valid);                 // 没有这个目标
}




// --- 多目标展开（TargetKind: AllEnemies / AllAllies / SingleAlly） ------------

// 毒雾：对全体敌人上 1 层中毒（伤害那半等 DamageResolver）。
void Test_Effect_PoisonAllEnemies() {
    const core::BattleConfig cfg = [] {
        core::BattleConfig made = MakeConfig(1, 0, 1 /*法师*/);
        made.enemyCount = 2;
        made.enemyIds[1] = 1;
        return made;
    }();
    const core::World world = CraftWorld(cfg, 71, [](core::BattleState& state) {
        GiveHandCard(state, 0, 10);  // 毒雾：2 费，全体敌人中毒 1
    });

    core::World playing = world;
    CHECK(playing.Step(PlayCard(0, 0, core::kNoActor)).code == StepCode::Ok);

    const core::BattleState& after = playing.State();
    CHECK(after.actorCount == 3);
    CHECK(Layers(after.actors[kEnemyActorBase], StatusId::Poison) == 1);
    CHECK(Layers(after.actors[static_cast<core::ActorId>(kEnemyActorBase + 1)], StatusId::Poison) == 1);
    CHECK(after.actors[0].energy == 1);
}

// 群愈：对全体己方治疗 4 + 修女 2 = 每个人回 6。
void Test_Effect_HealAllAllies() {
    const core::World world = CraftWorld(MakeConfig(2, 0, 2 /*修女 + 守卫*/), 72,
                                         [](core::BattleState& state) {
                                             state.actors[0].hp = 20;
                                             state.actors[1].hp = 20;
                                             GiveHandCard(state, 0, 17);  // 群愈
                                         });

    core::World playing = world;
    CHECK(playing.Step(PlayCard(0, 0, core::kNoActor)).code == StepCode::Ok);

    const core::BattleState& after = playing.State();
    CHECK(after.actors[0].hp == 26);
    CHECK(after.actors[1].hp == 26);
    CHECK(after.actors[0].energy == 1);
}

// 护壁：给指定的友方加盾（守卫攻击力 6 × 100% = 6），不是给自己。
void Test_Effect_ShieldSingleAlly() {
    const core::World world = CraftWorld(MakeConfig(2, 0, 2 /*修女 + 守卫*/), 73,
                                         [](core::BattleState& state) { GiveHandCard(state, 1, 25); });

    core::World playing = world;
    CHECK(playing.Step(PlayCard(1, 0, 0 /*队友*/)).code == StepCode::Ok);

    const core::BattleState& after = playing.State();
    CHECK(after.actors[0].shield == 6);
    CHECK(after.actors[1].shield == 3);  // 守卫自己回合开始那 3 点，没被动
    CHECK(after.actors[1].energy == 2);
}

// --- 遗物时机：出牌时（连击，id 2） -------------------------------------------

// 每打出一张攻击牌，出牌的人自己 +1 护盾（docs/02 §2.7）。
void Test_Relic_CardPlayedAttack() {
    const core::World world = CraftWorld(MakeConfig(1), 81, [](core::BattleState& state) {
        state.actors[0].relics[0] = 2;  // 连击
        state.actors[0].relicCount = 1;
        GiveHandCard(state, 0, 0);      // 战士「打击」是攻击牌
    });
    CHECK(world.State().actors[0].shield == 0);

    core::World playing = world;
    CHECK(playing.Step(PlayCard(0, 0, kEnemyActorBase)).code == StepCode::Ok);
    CHECK(playing.State().actors[0].shield == 1);
}

// 非攻击牌不触发连击。
void Test_Relic_CardPlayedNotAttack() {
    const core::World world = CraftWorld(MakeConfig(1), 82, [](core::BattleState& state) {
        state.actors[0].relics[0] = 2;  // 连击
        state.actors[0].relicCount = 1;
        GiveHandCard(state, 0, 5);      // 蓄能：不是攻击牌
    });

    core::World playing = world;
    CHECK(playing.Step(PlayCard(0, 0, core::kNoActor)).code == StepCode::Ok);
    CHECK(playing.State().actors[0].shield == 0);
}

// --- 遗物时机：回合结束（余烬，id 3） -----------------------------------------

// 余烬是直伤：对全体敌人 3 点，走 DealRawDamage 不走伤害八步，
// 所以战意的 +2 和敌人身上的脆弱都进不去（docs/02 §2.7）。
// 两人局各带一件 → 各结算一次，一回合共 6 点（docs/02 第 280 行）。
void Test_Relic_TurnEndEmberPerPlayer() {
    const core::World world = CraftWorld(MakeConfig(2), 84, [](core::BattleState& state) {
        for (std::uint8_t i = 0; i < 2; ++i) {
            state.actors[i].relics[0] = 3;  // 余烬
            state.actors[i].relics[1] = 0;  // 战意：+2 不该进直伤
            state.actors[i].relicCount = 2;
        }
        SetStatus(state.actors[kEnemyActorBase], StatusId::Vulnerable, 2);  // 也不该 ×1.5
    });
    const std::int16_t hpBefore = world.State().actors[kEnemyActorBase].hp;

    core::World playing = world;
    CHECK(playing.Step(EndTurn(0)).code == StepCode::Ok);
    CHECK(playing.State().actors[kEnemyActorBase].hp == static_cast<std::int16_t>(hpBefore - 3));

    CHECK(playing.Step(EndTurn(1)).code == StepCode::Ok);
    CHECK(playing.State().actors[kEnemyActorBase].hp == static_cast<std::int16_t>(hpBefore - 6));
}

// 出牌要发一条 CardMoved（手牌 → 弃牌堆），表现层靠它播飞牌动画。
void Test_Event_CardMoved() {
    const core::World world = CraftWorld(MakeConfig(1), 83, [](core::BattleState& state) {
        GiveHandCard(state, 0, 5);  // 蓄能
    });

    core::World playing = world;
    const core::StepResult result = playing.Step(PlayCard(0, 0, core::kNoActor));
    CHECK(result.code == StepCode::Ok);

    bool moved = false;
    for (std::uint16_t i = 0; i < result.eventCount; ++i) {
        const core::Event& event = result.events[i];
        if (event.type == core::EventType::CardMoved && event.movedToDiscard &&
            event.card == 5) {
            moved = true;
        }
    }
    CHECK(moved);
}

// --- 审阅意见 3：一张牌里"打敌人 + 给自己加盾" --------------------------------

// 「盾击」= 对敌人 80% 伤害 + 对**自己** +50% 护盾。Self 不消费 command.target，
// 所以传敌人是合法的（docs/01 §3 目标表、§4 那条"最多一个吃目标的类型"）。
// 曾经因为 Self 效果也要求 kNoActor，这张牌传谁都被判 TargetInvalid。
void Test_Card_MixedTarget() {
    const core::World world = CraftWorld(MakeConfig(1, 0, 3 /*守卫*/), 74,
                                         [](core::BattleState& state) { GiveHandCard(state, 0, 27); });

    // 牌里有 SingleEnemy 效果，不传目标就不该放行
    core::World noTarget = world;
    CHECK(noTarget.Step(PlayCard(0, 0, core::kNoActor)).code == StepCode::TargetInvalid);

    core::World playing = world;
    CHECK(playing.Step(PlayCard(0, 0, kEnemyActorBase)).code == StepCode::Ok);
    CHECK(playing.State().actors[0].shield == 6);  // 回合开始 3 + 盾击 50% × 攻击力 6 = 3
    CHECK(playing.State().actors[0].energy == 2);  // 3 - 1 费
}

// --- 审阅意见 4：能量上限 -----------------------------------------------------

// 能量上限 5（docs/02 §2.5）：蓄能 +2 顶到头就截断，不许突破。
void Test_Effect_EnergyCap() {
    const core::World world = CraftWorld(MakeConfig(1), 75, [](core::BattleState& state) {
        state.actors[0].energy = core::kMaxEnergy;
        GiveHandCard(state, 0, 5);  // 蓄能：1 费 +2
    });

    core::World playing = world;
    CHECK(playing.Step(PlayCard(0, 0, core::kNoActor)).code == StepCode::Ok);
    CHECK(playing.State().actors[0].energy == core::kMaxEnergy);  // 5 - 1 + 2 = 6 → 5
}

// 预览与实际结算同口径：满能量时蓄能实际是 5 → 4（扣费）→ 5（截断），只回 1 点。
// 不扣费会算成回 0，把这张牌显示成废牌（审核复核意见 4）。
void Test_Preview_EnergyCap() {
    const core::World world = CraftWorld(MakeConfig(1), 76, [](core::BattleState& state) {
        state.actors[0].energy = core::kMaxEnergy;
    });

    const core::SupportPreview preview = world.PreviewSupport(0, 5, core::kNoActor, 0);
    CHECK(preview.energy == 1);
    CHECK(preview.valid);
}

// 出不起费的蓄能牌不应报告支援收益；同一张牌能支付时仍可预览。
// （复核意见 6：能量不足时「蓄能」原本照样显示"回 2"）。
void Test_Preview_Unaffordable() {
    const core::World world = CraftWorld(MakeConfig(1), 77, [](core::BattleState& state) {
        state.actors[0].energy = 0;
    });

    const core::SupportPreview support = world.PreviewSupport(0, 5, core::kNoActor, 0);
    CHECK(!support.valid);
    CHECK(support.energy == 0);

    const core::World affordable = core::World::Create(MakeConfig(1), 77);
    const core::SupportPreview available = affordable.PreviewSupport(0, 5, core::kNoActor, 0);
    CHECK(available.valid);
    CHECK(available.energy == 2);
}

// K2b：用实际 World 建局并出牌，包含初始遗物战意，不靠人工计算结果。
void Test_Effect_K2bCards() {
    using namespace core;
    const int damage[] = {14,10,8,11};
    const int shield[] = {6,4,0,6};
    for (std::uint8_t c = 0; c < 4; ++c) {
        BattleConfig cfg = tests::MakeConfig(1, 0, c);
        cfg.enemyCount = 2;
        cfg.enemyIds[1] = 1;
        auto& player = cfg.players[0];
        player.hp = 34;
        player.relicCount = 1;
        player.relics[0] = 0;
        for (int j = 0; j < player.deckCount; ++j) player.deck[j] = 32 + c;
        World w = World::Create(cfg, 123);
        CHECK(w.IsValid());
        if (!w.IsValid()) continue;
        CHECK(w.State().actors[0].hand[0] == 32 + c);
        const int beforeShield = w.State().actors[0].shield;
        const int hp0 = w.State().actors[kEnemyActorBase].hp;
        const int hp1 = w.State().actors[kEnemyActorBase + 1].hp;
        const ActorId target = c == 2 ? kNoActor : kEnemyActorBase;
        CHECK(w.Step(PlayCard(0, 0, target)).code == StepCode::Ok);
        CHECK(w.State().actors[0].energy == 2);
        CHECK(w.State().actors[0].shield == beforeShield + shield[c]);
        CHECK(w.State().actors[0].hp == (c == 2 ? 39 : 34));
        CHECK(w.State().actors[kEnemyActorBase].hp == hp0 - damage[c]);
        CHECK(w.State().actors[kEnemyActorBase + 1].hp == hp1 - (c == 2 ? damage[c] : 0));
        CHECK(w.State().actors[0].discardCount == 1);
        CHECK(w.State().actors[0].discard[0] == 32 + c);
        if (c == 2) {
            // 恰好半血时晨曦仍伤害敌人，但治疗不触发。
            cfg.players[0].hp = 35;
            World half = World::Create(cfg, 123);
            CHECK(half.IsValid());
            CHECK(half.Step(PlayCard(0, 0, kNoActor)).code == StepCode::Ok);
            CHECK(half.State().actors[0].hp == 35);
            CHECK(half.State().actors[kEnemyActorBase].hp == hp0 - 8);
            // 按现有终局规则，最后一个敌人被伤害击倒后，后续治疗停止。
            cfg.players[0].hp = 34;
            cfg.enemyIds[0] = 5;
            cfg.enemyCount = 1;
            World finish = tests::CraftWorld(cfg, 123, [](BattleState& state) {
                state.actors[kEnemyActorBase].hp = 8;
            });
            CHECK(finish.Step(PlayCard(0, 0, kNoActor)).code == StepCode::Ok);
            CHECK(finish.State().outcome == Outcome::Victory);
            CHECK(finish.State().actors[0].hp == 34);
        }
    }
}

void Test_Effect_K2bRelics() {
    using namespace core;
    // 旧炉芯：只给持有者，低于半血才治疗；修女享受角色治疗加成。
    for (std::uint8_t c : {std::uint8_t(0), std::uint8_t(2)}) {
        for (int hp : {34,35}) {
            BattleConfig cfg = tests::MakeConfig(2, 5, c);
            cfg.players[0].hp = static_cast<std::int16_t>(hp);
            cfg.players[1].hp = 20;
            cfg.players[0].relics[0] = 4;
            cfg.players[0].relicCount = 1;
            World w = World::Create(cfg, 456);
            CHECK(w.IsValid());
            CHECK(w.Step(EndTurn(0)).code == StepCode::Ok);
            CHECK(w.State().actors[0].hp == hp + (hp == 34 ? (c == 2 ? 3 : 1) : 0));
            CHECK(w.State().actors[1].hp == 20);
            CHECK(w.State().phase == Phase::PlayerAction);
        }
    }
    // 荆棘环：持有者结束回合即给所有存活敌人上毒，敌方回合结算并衰减。
    BattleConfig cfg = tests::MakeConfig(2, 5);
    cfg.enemyCount = 2;
    cfg.enemyIds[1] = 5;
    cfg.players[0].relics[0] = 5;
    cfg.players[0].relicCount = 1;
    World w = World::Create(cfg, 789);
    CHECK(w.IsValid());
    CHECK(w.Step(EndTurn(0)).code == StepCode::Ok);
    for (ActorId e : {kEnemyActorBase, static_cast<ActorId>(kEnemyActorBase + 1)}) {
        CHECK(tests::Layers(w.State().actors[e], StatusId::Poison) == 1);
        CHECK(w.State().actors[e].hp == 16);
    }
    CHECK(w.Step(EndTurn(1)).code == StepCode::Ok);
    for (ActorId e : {kEnemyActorBase, static_cast<ActorId>(kEnemyActorBase + 1)}) {
        CHECK(tests::Layers(w.State().actors[e], StatusId::Poison) == 0);
        CHECK(w.State().actors[e].hp == 14);
    }
    CHECK(tests::Layers(w.State().actors[0], StatusId::Poison) == 0);
    CHECK(tests::Layers(w.State().actors[1], StatusId::Poison) == 0);
}
