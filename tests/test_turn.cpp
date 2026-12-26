// test_turn.cpp —— 回合推进、终局、错误码优先级与敌人意图（A 的验收用例）
//
// 规则来源：docs/01 §3.3 / §3.4 / §4、docs/02 §2.1 / §2.8。
// 建局与"人工局面"走 TestHelpers.h：Create → Save → 改 → 重算 checksum → Load。

#include <cstring>

#include "core/Core.h"

#include "TestHelpers.h"
#include "TestRunner.h"

namespace {

using namespace core;
using namespace tests;

Command EndTurn(ActorId actor) {
    Command cmd{};
    cmd.verb = Verb::EndTurn;
    cmd.actor = actor;
    return cmd;
}

Command PlayCard(ActorId actor, std::uint8_t handIndex) {
    Command cmd{};
    cmd.verb = Verb::PlayCard;
    cmd.actor = actor;
    cmd.handIndex = handIndex;
    cmd.target = kNoActor;
    return cmd;
}
Command PlayCard(ActorId actor, std::uint8_t handIndex, ActorId target) {
    Command cmd = PlayCard(actor, handIndex);
    cmd.target = target;
    return cmd;
}

}  // namespace

// 无效局面上调用 Step：一律 InternalError，状态不变（01 §6.1）。
void Test_Turn_InvalidWorld() {
    World world;
    CHECK(!world.IsValid());

    const Snapshot before = world.Save();
    const StepResult result = world.Step(EndTurn(0));
    CHECK(result.code == StepCode::InternalError);
    CHECK(result.eventCount == 0);
    CHECK(world.Save().checksum == before.checksum);
    CHECK(world.State().actorCount == 0);
}

// 建局校验（01 §6.1）：引用不存在的内容一律 IsValid() == false，且不崩。
// 同时守住建局不变量：actorCount、能量、满血、牌一张不少（01 §3.5）。
void Test_Turn_CreateRejectsBadConfig() {
    const BattleConfig good = MakeConfig(1, 0, 0);
    const World world = World::Create(good, 21);
    CHECK(world.IsValid());
    CHECK(world.State().actorCount == 2);
    CHECK(world.State().actors[0].energy == 3);
    CHECK(world.State().actors[0].hp == world.State().actors[0].maxHp);
    CHECK(world.State().actors[0].handCount + world.State().actors[0].drawCount +
              world.State().actors[0].discardCount == good.players[0].deckCount);

    const World two = World::Create(MakeConfig(2, 0, 0), 22);
    CHECK(two.State().actorCount == 3);

    BattleConfig badCharacter = MakeConfig(1, 0, 0);
    badCharacter.players[0].characterId = 9;  // 角色表只有 4 个
    CHECK(!World::Create(badCharacter, 23).IsValid());

    BattleConfig badCard = MakeConfig(1, 0, 0);
    badCard.players[0].deck[0] = 999;  // 卡表之外
    CHECK(!World::Create(badCard, 24).IsValid());

    BattleConfig badEnemy = MakeConfig(1, 999, 0);  // 敌人表之外
    CHECK(!World::Create(badEnemy, 25).IsValid());

    BattleConfig badHp = MakeConfig(1, 0, 0);
    badHp.players[0].hp = static_cast<std::int16_t>(kCharacters[0].maxHp + 1);
    CHECK(!World::Create(badHp, 26).IsValid());

    // 「战斗开始」遗物：只给持有者自己 +5 盾（02 §2.1 ①.2），id 1 = 铁誓
    BattleConfig withRelic = MakeConfig(1, 0, 0);
    withRelic.players[0].relics[0] = 1;
    withRelic.players[0].relicCount = 1;
    const World relicWorld = World::Create(withRelic, 27);
    CHECK(relicWorld.IsValid());
    CHECK(relicWorld.State().battleStartApplied);
    CHECK(relicWorld.State().actors[0].shield == 5);
}

// 敌人位下标（4）不是玩家：InvalidActor，且不改状态（01 §4 错误码优先级）。
void Test_Turn_InvalidActor() {
    World world = World::Create(MakeConfig(1), 11);
    CHECK(world.IsValid());

    const BattleState before = world.State();
    const StepResult result = world.Step(EndTurn(kEnemyActorBase));
    CHECK(result.code == StepCode::InvalidActor);
    CHECK(SameState(before, world.State()));
}

// 单人结束回合：同一 Step 里跑完 敌人行动 + 下一轮开始，回到 PlayerAction，
// 能量重置 3、抽回 5 张、hasEndedTurn 清回 false（01 §3.3、02 §2.1）。
void Test_Turn_SingleEndTurn() {
    World world = World::Create(MakeConfig(1), 5);
    CHECK(world.IsValid());

    const BattleState& start = world.State();
    CHECK(start.playerCount == 1);
    CHECK(start.actors[0].handCount == 5);
    CHECK(start.actors[0].energy == 3);

    const StepResult result = world.Step(EndTurn(0));
    CHECK(result.code == StepCode::Ok);

    const BattleState& next = world.State();
    CHECK(next.phase == Phase::PlayerAction);
    CHECK(next.actors[0].hasEndedTurn == false);
    CHECK(next.actors[0].energy == 3);
    CHECK(next.actors[0].handCount == 5);
}

// 两个人：A 结束后立刻回到 PlayerAction，B 还能继续出牌；
// A 再点一次结束不能重复结算（01 §3.3 第 2 条、§13.3）。
void Test_Turn_DoubleEndTurn() {
    World world = World::Create(MakeConfig(2), 6);
    CHECK(world.IsValid());

    CHECK(world.Step(EndTurn(0)).code == StepCode::Ok);
    CHECK(world.State().phase == Phase::PlayerAction);
    CHECK(world.State().actors[0].hasEndedTurn == true);
    CHECK(world.State().actors[1].hasEndedTurn == false);

    const StepResult again = world.Step(EndTurn(0));
    CHECK(again.code == StepCode::NotYourTurn);
}

// 两人都结束后才进敌人回合，然后下一轮两人都清标记、各自重置能量与手牌。
void Test_Turn_TwoPlayersEndTurn() {
    World world = World::Create(MakeConfig(2), 7);
    CHECK(world.IsValid());

    CHECK(world.Step(EndTurn(0)).code == StepCode::Ok);
    CHECK(world.Step(EndTurn(1)).code == StepCode::Ok);

    const BattleState& next = world.State();
    CHECK(next.phase == Phase::PlayerAction);
    CHECK(next.actors[0].hasEndedTurn == false);
    CHECK(next.actors[1].hasEndedTurn == false);
    CHECK(next.actors[0].energy == 3);
    CHECK(next.actors[1].energy == 3);
    CHECK(next.actors[1].handCount == 5);
}

// 守卫的回合开始效果：+3 护盾（02 §2.1 ①、02 §2.6）。
// Create 必须已经把第一个 PlayerStart 结算完，否则玩家第一回合无牌可出。
void Test_Turn_GuardStartShield() {
    World world = World::Create(MakeConfig(1, 0, 3), 9);
    CHECK(world.IsValid());
    CHECK(world.State().actors[0].shield == 3);
    CHECK(world.State().phase == Phase::PlayerAction);
}

// 被拒绝的命令必须逐字节不改状态（01 §4 事务性）。
void Test_Turn_RejectedKeepsState() {
    World world = World::Create(MakeConfig(1), 13);
    CHECK(world.IsValid());

    const Snapshot before = world.Save();
    const StepResult result = world.Step(PlayCard(0, kMaxHand));  // 10，越界
    CHECK(result.code == StepCode::HandIndexOutOfRange);
    CHECK(world.Save().checksum == before.checksum);
    CHECK(world.State().actors[0].handCount == 5);
    CHECK(world.State().actors[0].energy == 3);
}

// 敌人真的行动了：E00 第 1 招「直击」直伤 12（docs/07），单人无盾 → 掉 12 血。
void Test_Turn_EnemyActsAfterRound() {
    World world = World::Create(MakeConfig(1, 0, 0), 17);
    CHECK(world.IsValid());

    const std::int16_t maxHp = world.State().actors[0].maxHp;
    CHECK(maxHp > 12);

    CHECK(world.Step(EndTurn(0)).code == StepCode::Ok);
    CHECK(world.State().actors[0].hp == static_cast<std::int16_t>(maxHp - 12));
}


// --- 敌人意图（02 §2.8：固定序列出招、按 phaseHpPct 切第二阶段） ---------------

// 开局就算好第一招：E01 的序列是 3 / 4 / 5，此时是第 0 招。
void Test_Enemy_IntentAtStart() {
    const World world = World::Create(MakeConfig(1, 1), 71);
    CHECK(world.IsValid());

    const BattleState& state = world.State();
    CHECK(state.actors[kEnemyActorBase].intent == kEnemies[1].intents[0]);
    CHECK(state.actors[kEnemyActorBase].intentTarget == 0);
    CHECK(state.actors[kEnemyActorBase].enemyScriptIndex == 1);
}

// 一轮走完换下一招。
void Test_Enemy_IntentNextRound() {
    World world = World::Create(MakeConfig(1, 1), 72);
    CHECK(world.Step(EndTurn(0)).code == StepCode::Ok);
    CHECK(world.State().actors[kEnemyActorBase].intent == kEnemies[1].intents[1]);
}

// 序列走完从头循环：三轮之后又回到第 0 招。
void Test_Enemy_IntentWraps() {
    World world = World::Create(MakeConfig(1, 1), 73);
    for (int i = 0; i < 3; ++i) {
        CHECK(world.Step(EndTurn(0)).code == StepCode::Ok);
    }
    CHECK(world.State().actors[kEnemyActorBase].intent == kEnemies[1].intents[0]);
}

// 首领血量掉到 50% 以下切第二阶段，换到第二段招式（intents[3]）。
void Test_Enemy_PhaseTwo() {
    const World world = tests::CraftWorld(MakeConfig(1, 2), 74, [](BattleState& state) {
        state.actors[kEnemyActorBase].hp = 80;  // 180 × 50% = 90 以下
    });
    CHECK(!world.State().actors[kEnemyActorBase].enemyPhaseTwo);

    World playing = world;
    CHECK(playing.Step(EndTurn(0)).code == StepCode::Ok);
    CHECK(playing.State().actors[kEnemyActorBase].enemyPhaseTwo);
    CHECK(playing.State().actors[kEnemyActorBase].intent == kEnemies[2].intents[3]);
}

// --- 七级错误码优先级与事务性（01 §4） ----------------------------------------

// 阶段不对：不在 PlayerAction 一律 IllegalPhase。
void Test_Step_IllegalPhase() {
    World world = tests::CraftWorld(MakeConfig(1), 81, [](BattleState& state) {
        state.phase = Phase::EnemyTurn;
    });
    CHECK(world.Step(EndTurn(0)).code == StepCode::IllegalPhase);
}

// 战斗已经结束：BattleOver 排在最前面，连 actor 都不看。
void Test_Step_BattleOver() {
    World world = tests::CraftWorld(MakeConfig(1), 82, [](BattleState& state) {
        state.outcome = Outcome::Victory;
    });
    CHECK(world.Step(EndTurn(kEnemyActorBase)).code == StepCode::BattleOver);
}

// 已经结束回合的人再点：NotYourTurn，且状态逐字节不变。
void Test_Step_NotYourTurn() {
    const World world = tests::CraftWorld(MakeConfig(1), 83, [](BattleState& state) {
        state.actors[0].hasEndedTurn = true;
    });
    const Snapshot before = world.Save();

    World playing = world;
    CHECK(playing.Step(EndTurn(0)).code == StepCode::NotYourTurn);
    CHECK(playing.Save().checksum == before.checksum);
}

// 优先级：NotYourTurn 在 HandIndexOutOfRange 之前。
void Test_Step_NotYourTurnBeforeHandIndex() {
    const World world = tests::CraftWorld(MakeConfig(1), 84, [](BattleState& state) {
        state.actors[0].hasEndedTurn = true;
    });
    World playing = world;
    CHECK(playing.Step(PlayCard(0, 9, kEnemyActorBase)).code == StepCode::NotYourTurn);
}

// 优先级：能量不够在目标不合法之前。
void Test_Step_EnergyBeforeTarget() {
    const World world = tests::CraftWorld(MakeConfig(1), 85, [](BattleState& state) {
        tests::GiveHandCard(state, 0, 0);  // 战士「打击」，1 费
        state.actors[0].energy = 0;
    });
    World playing = world;
    // 目标也传了 kNoActor（本该 TargetInvalid），但能量先判
    CHECK(playing.Step(PlayCard(0, 0, kNoActor)).code == StepCode::NotEnoughEnergy);
}

// 目标不合法：打敌人的牌没指目标 / 指了友方。
void Test_Step_TargetInvalid() {
    const World world = tests::CraftWorld(MakeConfig(1), 86, [](BattleState& state) {
        tests::GiveHandCard(state, 0, 0);
    });
    World playing = world;
    CHECK(playing.Step(PlayCard(0, 0, kNoActor)).code == StepCode::TargetInvalid);
    CHECK(playing.Step(PlayCard(0, 0, 0)).code == StepCode::TargetInvalid);
    CHECK(playing.Save().checksum == world.Save().checksum);  // 被拒的都不改状态
}

// --- 终局判定与敌人选目标 -----------------------------------------------------

// 最后一个敌人倒下就胜利：敌人血为 0 的局面下推一轮，SettleOutcome 直接判 Victory。
void Test_Outcome_Victory() {
    const World world = tests::CraftWorld(MakeConfig(1), 91, [](BattleState& state) {
        state.actors[kEnemyActorBase].hp = 0;
    });
    World playing = world;
    CHECK(playing.Step(EndTurn(0)).code == StepCode::Ok);
    CHECK(playing.State().outcome == Outcome::Victory);
    CHECK(playing.State().phase == Phase::BattleOver);
}

// 敌人选目标只从存活玩家中挑：0 号倒下时，重选也只能落到 1 号。
void Test_Enemy_SkipsDeadPlayer() {
    const World world = tests::CraftWorld(MakeConfig(2, 0, 0), 92, [](BattleState& state) {
        tests::KillPlayer(state, 0);
    });
    // 建局时两人都活着，目标随机（可能是 0 也可能是 1），这里只要求它是存活玩家
    const ActorId atStart = world.State().actors[kEnemyActorBase].intentTarget;
    CHECK(atStart == 0 || atStart == 1);

    World playing = world;
    CHECK(playing.Step(EndTurn(1)).code == StepCode::Ok);
    CHECK(playing.State().actors[kEnemyActorBase].intentTarget == 1);  // 只剩 1 号活着
}

// 选目标是真的摇号：同一 seed 两遍完全一致（A1 判据「同种子两遍一致」）。
void Test_Enemy_RandomTargetDeterministic() {
    World a = World::Create(MakeConfig(2), 97);
    World b = World::Create(MakeConfig(2), 97);
    CHECK(SnapshotChecksum(a.State()) == SnapshotChecksum(b.State()));

    for (int round = 0; round < 3; ++round) {
        CHECK(a.Step(EndTurn(0)).code == StepCode::Ok);
        CHECK(b.Step(EndTurn(0)).code == StepCode::Ok);
        CHECK(a.Step(EndTurn(1)).code == StepCode::Ok);
        CHECK(b.Step(EndTurn(1)).code == StepCode::Ok);
        CHECK(SnapshotChecksum(a.State()) == SnapshotChecksum(b.State()));
    }
    CHECK(SnapshotChecksum(a.State()) == SnapshotChecksum(b.State()));  // 逐轮再比一次收尾
}

// 两个活着的玩家会被轮流点名，不是永远打 0 号（换掉"取最小下标"的验收线）。
void Test_Enemy_RandomTargetHitsBoth() {
    World world = World::Create(MakeConfig(2), 98);
    bool sawZero = false;
    bool sawOne = false;
    for (int round = 0; round < 6; ++round) {
        const ActorId target = world.State().actors[kEnemyActorBase].intentTarget;
        sawZero = sawZero || target == 0;
        sawOne = sawOne || target == 1;
        CHECK(world.Step(EndTurn(0)).code == StepCode::Ok);
        CHECK(world.Step(EndTurn(1)).code == StepCode::Ok);
    }
    CHECK(sawZero);
    CHECK(sawOne);
}

// 敌人的加盾招式（E00 第 2 招「戒备」+8 盾）：不需要伤害八步也能验证执行链路。
void Test_Enemy_ShieldAction() {
    World world = World::Create(MakeConfig(1, 0), 93);
    CHECK(world.Step(EndTurn(0)).code == StepCode::Ok);   // 第 1 轮：执行直击，换成「戒备」
    CHECK(world.Step(EndTurn(0)).code == StepCode::Ok);   // 第 2 轮：执行「戒备」

    CHECK(world.State().actors[kEnemyActorBase].shield == 8);
    CHECK(world.State().actors[kEnemyActorBase].intent == kEnemies[0].intents[2]);
}

// 一轮 Step 的阶段事件：PlayerEnd → EnemyTurn → PlayerStart → PlayerAction（01 §3.3）。
void Test_Event_RoundPhases() {
    World world = World::Create(MakeConfig(1), 94);
    const StepResult result = world.Step(EndTurn(0));
    CHECK(result.code == StepCode::Ok);

    bool enemyTurn = false;
    bool playerStart = false;
    bool playerAction = false;
    bool energyReset = false;
    for (std::uint16_t i = 0; i < result.eventCount; ++i) {
        const Event& event = result.events[i];
        if (event.type == EventType::PhaseChanged) {
            enemyTurn = enemyTurn || event.phase == Phase::EnemyTurn;
            playerStart = playerStart || event.phase == Phase::PlayerStart;
            playerAction = playerAction || event.phase == Phase::PlayerAction;
        }
        if (event.type == EventType::EnergyChanged && event.target == 0 && event.index == 3) {
            energyReset = true;
        }
    }
    CHECK(enemyTurn);
    CHECK(playerStart);
    CHECK(playerAction);
    CHECK(energyReset);
}

// 两个敌人各自出招、各自推进序列。
void Test_Enemy_MultipleEnemiesAct() {
    const BattleConfig cfg = [] {
        BattleConfig made = MakeConfig(1, 0);
        made.enemyCount = 2;
        made.enemyIds[1] = 1;
        return made;
    }();
    World world = World::Create(cfg, 95);
    CHECK(world.State().actorCount == 3);
    CHECK(world.State().actors[kEnemyActorBase].intent == kEnemies[0].intents[0]);
    CHECK(world.State().actors[kEnemyActorBase + 1].intent == kEnemies[1].intents[0]);

    CHECK(world.Step(EndTurn(0)).code == StepCode::Ok);
    CHECK(world.State().actors[kEnemyActorBase].intent == kEnemies[0].intents[1]);
    CHECK(world.State().actors[kEnemyActorBase + 1].intent == kEnemies[1].intents[1]);
}

// 意图指的那名玩家已经倒下：出手时不会打在死人身上（docs/02 §2.8「目标死了」）。
void Test_Enemy_RetargetsWhenTargetDies() {
    const World world = tests::CraftWorld(MakeConfig(2, 0, 0), 96, [](BattleState& state) {
        tests::KillPlayer(state, 0);  // 0 号倒下，但敌人意图还指着它
        state.actors[kEnemyActorBase].intentTarget = 0;
    });

    World playing = world;
    CHECK(playing.Step(EndTurn(1)).code == StepCode::Ok);
    CHECK(playing.State().actors[kEnemyActorBase].intentTarget == 1);
}

// --- 复核意见 2：跨轮连点结束回合 ----------------------------------------------

// 命令带 `Command.round`，与当前回合不符就直接 `StaleRequest`、不结算。
// 同一回合内的第二次由 `hasEndedTurn` 挡（`turn:double-end`），跨轮只能比回合号。
void Test_Turn_StaleRoundRejected() {
    World world = World::Create(MakeConfig(1), 91);
    CHECK(world.IsValid());

    Command end = EndTurn(0);
    end.round = world.State().round;  // 当前回合，合法
    CHECK(world.Step(end).code == StepCode::Ok);

    const std::uint16_t nextRound = world.State().round;
    CHECK(nextRound == static_cast<std::uint16_t>(end.round + 1));
    CHECK(world.State().phase == Phase::PlayerAction);

    // 迟到的重复命令仍带着旧 round：拒绝，且不能把新回合的回合结束掉
    CHECK(world.Step(end).code == StepCode::StaleRequest);
    CHECK(world.State().round == nextRound);
    CHECK(world.State().phase == Phase::PlayerAction);
}

// --- 复核意见 5：开战洗抽牌堆 -------------------------------------------------

// 建局必须先洗抽牌堆、再结算第一个 PlayerStart（docs/01 §6.1、§9 用点 2）。
// 判据不看洗成什么样，只看"牌序不等于配置里的原始顺序"（洗成原序的概率 1/10!）。
// 这条现在是红的：`DeckOps::ShuffleDraw` 是空桩，等牌堆模块落地自动转绿。
void Test_Turn_CreateShuffles() {
    const BattleConfig cfg = MakeConfig(1);
    const World world = World::Create(cfg, 92);
    CHECK(world.IsValid());

    const ActorState& player = world.State().actors[kPlayerActorBase];
    CHECK(player.drawCount > 0);

    bool sameAsConfigured = true;
    for (std::uint16_t i = 0; i < player.drawCount && i < cfg.players[0].deckCount; ++i) {
        if (player.draw[i] != cfg.players[0].deck[i]) {
            sameAsConfigured = false;
            break;
        }
    }
    CHECK(!sameAsConfigured);
}

// --- DoD 第 6 条：同一剧本 1 人 / 2 人各跑一遍，玩家 0 的规则结果一致 -----------

// 用首领的「群袭」（对全体玩家 10 点物理）作为共同剧本：它不挑单体目标，
// 所以两种人数下玩家 0 受到的伤害相同；把下一招固定到 8 号「铁壁」，
// 避免第二轮的单体随机目标影响对照。
// 只比玩家 0 的规则字段（卡牌结算、承伤、护盾、状态、回合/阶段）与敌人的结算字段，
// 不比牌序：两人模式多抽了 1 号的手牌，随机流本来就不同（02 §2.11）。
void Test_Turn_SoloVsDuoRules() {
    const auto craft = [](BattleState& state) {
        GiveHandCard(state, 0, 0);  // 战士「打击」，打首领 8 + 2 = 10
        ActorState& boss = state.actors[kEnemyActorBase];
        boss.intent = 7;             // 群袭：对全体玩家 10 点物理
        boss.intentTarget = 0;
        boss.enemyScriptIndex = 2;   // 这一招之后按序列轮到 8 号「铁壁」
    };
    World solo = CraftWorld(MakeConfig(1, 2 /*首领*/), 101, craft);
    World duo = CraftWorld(MakeConfig(2, 2 /*首领*/), 101, craft);
    CHECK(solo.IsValid());
    CHECK(duo.IsValid());
    CHECK(solo.State().playerCount == 1);
    CHECK(duo.State().playerCount == 2);

    // 开局时玩家 0 的状态相同（同一角色、同一种子、同一张起手牌）。
    CHECK(solo.State().actors[0].hp == duo.State().actors[0].hp);
    CHECK(solo.State().actors[0].handCount == duo.State().actors[0].handCount);

    // 同一个动作：玩家 0 打出「打击」。
    const std::int16_t enemyHp = solo.State().actors[kEnemyActorBase].hp;
    CHECK(solo.Step(PlayCard(0, 0, kEnemyActorBase)).code == StepCode::Ok);
    CHECK(duo.Step(PlayCard(0, 0, kEnemyActorBase)).code == StepCode::Ok);
    CHECK(solo.State().actors[kEnemyActorBase].hp == static_cast<std::int16_t>(enemyHp - 10));
    CHECK(duo.State().actors[kEnemyActorBase].hp == solo.State().actors[kEnemyActorBase].hp);

    // 结束第 1 轮：单人直接进敌人回合；双人等 1 号结束后才进。
    CHECK(solo.Step(EndTurn(0)).code == StepCode::Ok);
    CHECK(duo.Step(EndTurn(0)).code == StepCode::Ok);
    CHECK(duo.Step(EndTurn(1)).code == StepCode::Ok);

    const BattleState& soloAfter = solo.State();
    const BattleState& duoAfter = duo.State();
    CHECK(soloAfter.outcome == Outcome::Ongoing);
    CHECK(duoAfter.outcome == Outcome::Ongoing);
    CHECK(soloAfter.phase == Phase::PlayerAction);
    CHECK(duoAfter.phase == Phase::PlayerAction);
    CHECK(soloAfter.round == 2);
    CHECK(duoAfter.round == 2);

    // 玩家 0 的规则结果逐项一致。
    CHECK(soloAfter.actors[0].hp == duoAfter.actors[0].hp);
    CHECK(soloAfter.actors[0].hp ==
          static_cast<std::int16_t>(soloAfter.actors[0].maxHp - 10));  // 群袭 10
    CHECK(soloAfter.actors[0].shield == duoAfter.actors[0].shield);
    CHECK(soloAfter.actors[0].energy == duoAfter.actors[0].energy);
    CHECK(soloAfter.actors[0].handCount == duoAfter.actors[0].handCount);
    CHECK(soloAfter.actors[0].hasEndedTurn == false);
    CHECK(duoAfter.actors[0].hasEndedTurn == false);
    CHECK(Layers(soloAfter.actors[0], StatusId::Poison) ==
          Layers(duoAfter.actors[0], StatusId::Poison));
    CHECK(Layers(soloAfter.actors[0], StatusId::Vulnerable) ==
          Layers(duoAfter.actors[0], StatusId::Vulnerable));

    // 敌人的结算字段也一致：血量、意图、下一招。
    CHECK(soloAfter.actors[kEnemyActorBase].hp == duoAfter.actors[kEnemyActorBase].hp);
    CHECK(soloAfter.actors[kEnemyActorBase].intent ==
          duoAfter.actors[kEnemyActorBase].intent);
    CHECK(soloAfter.actors[kEnemyActorBase].intent == 8);  // 铁壁
}

// --- DoD 第 7 条：首轮清盾（先全队清、再发「战斗开始」遗物的盾） ---------------

// 两个人各带「铁誓」（战斗开始 +5 盾）。建局时先清全队盾、再发遗物盾，
// 所以两个人的开场盾都在；进入第 2 轮时先清掉上一轮的盾，且「战斗开始」不再发一次。
void Test_Turn_RoundStartClearsShield() {
    BattleConfig cfg = MakeConfig(2, 0, 0);
    for (std::uint8_t i = 0; i < 2; ++i) {
        cfg.players[i].relics[0] = 1;  // 铁誓
        cfg.players[i].relicCount = 1;
    }
    World world = World::Create(cfg, 102);
    CHECK(world.IsValid());
    CHECK(world.State().round == 1);
    CHECK(world.State().battleStartApplied);
    CHECK(world.State().actors[0].shield == 5);  // 第 1 轮的开场盾没有被自己清掉
    CHECK(world.State().actors[1].shield == 5);

    CHECK(world.Step(EndTurn(0)).code == StepCode::Ok);
    const StepResult result = world.Step(EndTurn(1));
    CHECK(result.code == StepCode::Ok);

    // 第 2 轮开头：上一轮残留的盾清零，且「战斗开始」遗物不再触发。
    bool sawShieldCleared = false;
    for (std::uint16_t i = 0; i < result.eventCount; ++i) {
        const Event& event = result.events[i];
        if (event.type == EventType::ShieldCleared && event.target < 2) {
            sawShieldCleared = true;
        }
    }
    CHECK(sawShieldCleared);
    CHECK(world.State().round == 2);
    CHECK(world.State().battleStartApplied);
    CHECK(world.State().actors[0].shield == 0);
    CHECK(world.State().actors[1].shield == 0);
}

// K2a：真实执行每种新普通敌的完整循环，单体伤害和自身护盾分别校验。
void Test_Enemy_K2Cycles() {
    const std::uint16_t ids[] = {0, 1, 3, 4, 5};
    const int hpLoss[][3] = {{12,0,6}, {7,0,13}, {6,12,0}, {4,5,0}, {3,4,0}};
    const int shield[][3] = {{0,8,0}, {0,6,0}, {}, {}, {}};
    for (int i = 0; i < 5; ++i) {
        World world = World::Create(MakeConfig(1, ids[i]), 123);
        CHECK(world.IsValid());
        if (!world.IsValid()) continue;
        const auto& def = kEnemies[ids[i]];
        CHECK(world.State().actors[kEnemyActorBase].hp == def.maxHp);
        for (int r = 0; r < def.intentCount; ++r) {
            CHECK(world.State().actors[kEnemyActorBase].intent == def.intents[r]);
            const int before = world.State().actors[0].hp;
            CHECK(world.Step(EndTurn(0)).code == StepCode::Ok);
            CHECK(world.State().actors[0].hp == before - hpLoss[i][r]);
            CHECK(world.State().actors[kEnemyActorBase].shield == shield[i][r]);
        }
        CHECK(world.State().actors[kEnemyActorBase].intent == def.intents[0]);
    }
}

void Test_Enemy_K2MiniBossPhase() {
    World full = World::Create(MakeConfig(1, 6), 124);
    CHECK(full.IsValid());
    CHECK(full.State().actors[kEnemyActorBase].intent == 18);
    CHECK(full.Step(EndTurn(0)).code == StepCode::Ok);
    CHECK(full.State().actors[0].hp == 62);
    CHECK(full.State().actors[kEnemyActorBase].intent == 19);
    CHECK(full.Step(EndTurn(0)).code == StepCode::Ok);
    CHECK(full.State().actors[kEnemyActorBase].shield == 8);
    CHECK(full.State().actors[kEnemyActorBase].intent == 20);
    CHECK(full.Step(EndTurn(0)).code == StepCode::Ok);
    CHECK(full.State().actors[0].hp == 48);
    CHECK(full.State().actors[kEnemyActorBase].intent == 18);

    World half = CraftWorld(MakeConfig(1, 6), 125, [](BattleState& state) {
        state.actors[kEnemyActorBase].hp = 39;
    });
    CHECK(half.Step(EndTurn(0)).code == StepCode::Ok);
    CHECK(!half.State().actors[kEnemyActorBase].enemyPhaseTwo);
    CHECK(half.State().actors[kEnemyActorBase].intent == 19);

    World below = CraftWorld(MakeConfig(2, 6), 126, [](BattleState& state) {
        state.actors[kEnemyActorBase].hp = 38;
        state.actors[kEnemyActorBase].intentTarget = 0;
    });
    CHECK(below.State().actors[kEnemyActorBase].intent == 18);
    CHECK(below.Step(EndTurn(0)).code == StepCode::Ok);
    CHECK(below.Step(EndTurn(1)).code == StepCode::Ok);
    CHECK(below.State().actors[0].hp == 62); // 先执行已显示的第一阶段意图
    CHECK(below.State().actors[1].hp == 70);
    CHECK(below.State().actors[kEnemyActorBase].enemyPhaseTwo);
    CHECK(below.State().actors[kEnemyActorBase].intent == 21);
    CHECK(below.Step(EndTurn(0)).code == StepCode::Ok);
    CHECK(below.Step(EndTurn(1)).code == StepCode::Ok);
    CHECK(below.State().actors[0].hp == 55);
    CHECK(below.State().actors[1].hp == 63);
    CHECK(below.State().actors[kEnemyActorBase].intent == 22);
    CHECK(below.Step(EndTurn(0)).code == StepCode::Ok);
    CHECK(below.Step(EndTurn(1)).code == StepCode::Ok);
    CHECK(below.State().actors[kEnemyActorBase].intent == 21);
}

void Test_Enemy_K2SameTypeGroup() {
    BattleConfig cfg = MakeConfig(1, 5);
    cfg.enemyCount = 3;
    cfg.enemyIds[1] = cfg.enemyIds[2] = 5;
    World world = World::Create(cfg, 127);
    CHECK(world.IsValid());
    CHECK(world.Step(EndTurn(0)).code == StepCode::Ok);
    CHECK(world.State().actors[0].hp == 61);
    for (int i = 0; i < 3; ++i) {
        CHECK(world.State().actors[kEnemyActorBase + i].hp == 16);
        CHECK(world.State().actors[kEnemyActorBase + i].intent == 17);
    }
    // 一个甲虫死亡后，其他两个仍分别行动，不共享脚本进度或生命。
    Snapshot snapshot = world.Save();
    snapshot.state.actors[kEnemyActorBase].hp = 0;
    snapshot.checksum = SnapshotChecksum(snapshot.state);
    CHECK(world.Load(snapshot));
    CHECK(world.Step(EndTurn(0)).code == StepCode::Ok);
    CHECK(world.State().actors[0].hp == 53);
    CHECK(world.State().actors[kEnemyActorBase].hp == 0);
    CHECK(world.State().actors[kEnemyActorBase].intent == 17);
    CHECK(world.State().actors[kEnemyActorBase + 1].intent == 16);
    CHECK(world.State().actors[kEnemyActorBase + 2].intent == 16);
}

// Regression for the v0.2-beta manual report: three beetles each hit for 4.
// A mage with shield 9 must lose 3 HP (4+4 absorbed, then 1 shield + 3 HP).
// With 14 shield (e.g. Iron Oath's +5 plus Shield +9) all 12 is absorbed.
void Test_Enemy_ThreeBeetlesVsShield() {
    BattleConfig cfg = MakeConfig(1, 5, 1 /*法师*/);
    cfg.enemyCount = 3;
    cfg.enemyIds[1] = cfg.enemyIds[2] = 5;
    const int shields[] = {9, 14};
    for (int shield : shields) {
        World base = World::Create(cfg, 127);
        CHECK(base.IsValid());
        CHECK(base.Step(EndTurn(0)).code == StepCode::Ok);
        CHECK(base.State().actors[0].hp == 61);  // first beetle volley: 3 each

        // The next volley is 4 from each beetle. Put the mage back to full HP
        // and give only the shield under test, keeping the turn/script state.
        Snapshot snapshot = base.Save();
        snapshot.state.actors[0].hp = 70;
        snapshot.state.actors[0].shield = static_cast<std::int16_t>(shield);
        for (int i = 0; i < 3; ++i)
            CHECK(snapshot.state.actors[kEnemyActorBase + i].intent == 17);
        snapshot.checksum = SnapshotChecksum(snapshot.state);
        World world;
        CHECK(world.Load(snapshot));

        const StepResult result = world.Step(EndTurn(0));
        CHECK(result.code == StepCode::Ok);
        int hits = 0, absorbed = 0, lost = 0;
        for (std::uint16_t i = 0; i < result.eventCount; ++i) {
            const Event& event = result.events[i];
            if (event.type != EventType::Damage || event.target != 0) continue;
            ++hits;
            absorbed += event.shieldAbsorbed;
            lost += event.hpLost;
        }
        const int expectedAbsorbed = shield < 12 ? shield : 12;
        const int expectedLost = shield < 12 ? 12 - shield : 0;
        CHECK(hits == 3);
        CHECK(absorbed == expectedAbsorbed);
        CHECK(lost == expectedLost);
        CHECK(world.State().actors[0].hp == 70 - expectedLost);
    }
}
