// test_chapter.cpp —— A6：无界面把一整章打完（G4：核心全绿 + 流程串通）
//
// 和 `test_adventure.cpp` 的 `adventure:full-chapter` 差别在这里：
// 那边用 `MakeFinalBattleState` 造一个战果交给 `ApplyBattleResult`，只验冒险层；
// 这里每一个战斗节点都真的 `World::Create` 建局、真的出牌、把 `World::State()`
// 原样交给 `ApplyBattleResult`，验的是"战斗核心与冒险接得上"，全程不碰界面。
//
// 策略是固定的（先花能量 / 抽牌，再攻击，最后上盾 / 治疗），所以同种子结果可复现；
// 它不代表最优打法，只用来证明这条链路能跑通。
#include "TestHelpers.h"

namespace {

using namespace core;

// 一场最多走这么多 Step：一张牌一步、一次结束回合一到两步，正常一场几十步。
constexpr unsigned kStepLimit = 600;

bool HasEffect(const CardDef& card, EffectVerb verb) {
    for (std::uint8_t i = 0; i < card.effectCount; ++i) {
        if (card.effects[i].verb == verb) {
            return true;
        }
    }
    return false;
}

bool NeedsEnemyTarget(const CardDef& card) {
    for (std::uint8_t i = 0; i < card.effectCount; ++i) {
        if (card.effects[i].target == TargetKind::SingleEnemy) {
            return true;
        }
    }
    return false;
}

bool NeedsAllyTarget(const CardDef& card) {
    for (std::uint8_t i = 0; i < card.effectCount; ++i) {
        if (card.effects[i].target == TargetKind::SingleAlly) {
            return true;
        }
    }
    return false;
}

// 0 = 能量 / 抽牌（先把资源换出来），1 = 攻击，2 = 其余（护盾 / 治疗 / 上状态）
int PolicyPass(const CardDef& card) {
    if (HasEffect(card, EffectVerb::Energy) || HasEffect(card, EffectVerb::Draw)) {
        return 0;
    }
    return IsAttackCard(card) ? 1 : 2;
}

ActorId FirstLivingEnemy(const BattleState& state) {
    for (std::uint8_t i = 0; i < state.enemyCount; ++i) {
        const ActorId slot = static_cast<ActorId>(kEnemyActorBase + i);
        if (state.actors[slot].hp > 0) {
            return slot;
        }
    }
    return kNoActor;
}

Command ChooseCommand(const BattleState& state, ActorId actor) {
    const ActorState& me = state.actors[actor];

    for (int pass = 0; pass < 3; ++pass) {
        for (std::uint8_t i = 0; i < me.handCount; ++i) {
            const CardDef& card = kCards[me.hand[i]];

            if (card.cost > me.energy || PolicyPass(card) != pass) {
                continue;
            }

            ActorId target = kNoActor;

            if (NeedsEnemyTarget(card)) {
                target = FirstLivingEnemy(state);
                if (target == kNoActor) {
                    continue;  // 没有活着的敌人，这张牌打不出去
                }
            } else if (NeedsAllyTarget(card)) {
                target = actor;  // 单人局，友方目标就是自己
            }

            Command cmd{};
            cmd.verb = Verb::PlayCard;
            cmd.actor = actor;
            cmd.handIndex = i;
            cmd.target = target;
            cmd.round = state.round;
            return cmd;
        }
    }

    Command cmd{};
    cmd.verb = Verb::EndTurn;
    cmd.actor = actor;
    cmd.round = state.round;
    return cmd;
}

// 真打一场：建局 → 自动出牌 → 交出终局状态
bool PlayBattle(const BattleConfig& config, std::uint32_t seed, BattleState& final) {
    World world = World::Create(config, seed);
    CHECK(world.IsValid());
    if (!world.IsValid()) {
        return false;
    }

    unsigned steps = 0;
    while (world.State().outcome == Outcome::Ongoing) {
        if (steps >= kStepLimit) {
            CHECK(false);  // 打不完说明卡住了，别让用例挂死
            return false;
        }

        const StepResult result = world.Step(ChooseCommand(world.State(), kPlayerActorBase));
        CHECK(result.code == StepCode::Ok);
        if (result.code != StepCode::Ok) {
            return false;
        }
        ++steps;
    }

    final = world.State();
    return true;
}

struct ChapterResult {
    RunOutcome outcome = RunOutcome::Ongoing;
    std::uint8_t battles = 0;    // 实际打了几场（战败会更少）
    bool finished = false;       // 走到终局且中途每一步都对上约定
};

// 走完一章：地图路径照 D1（两次分叉各一条），战斗节点真打，宝箱选一件，营火不打架。
ChapterResult PlayChapter(std::uint8_t characterId, std::uint32_t seed) {
    ChapterResult result;

    Adventure adventure = Adventure::Create(characterId, seed);
    CHECK(adventure.IsValid());
    if (!adventure.IsValid()) {
        return result;
    }

    // 两条完整路线：上支路经过 S01/S02/S07/S08，下支路经过 S03/S04/S09/S10。
    const std::uint8_t routes[2][9] = {
        {0, 1, 2, 5, 6, 7, 8, 11, 12},
        {0, 3, 4, 5, 6, 9, 10, 11, 12},
    };
    const std::uint8_t* route = routes[characterId == 0 ? 0 : 1];

    for (std::uint8_t step = 0; step < 9; ++step) {
        const std::uint8_t node = route[step];
        const std::int16_t hpBefore = adventure.State().hp;

        CHECK(adventure.EnterNode(node).code == RunCode::Ok);

        const RunState& entered = adventure.State();
        CHECK(entered.currentNode == node);

        if (entered.nodes[node].kind == static_cast<std::uint8_t>(NodeKind::Rest)) {
            const int expected = hpBefore + OneSeventhRecovery(entered.maxHp);
            CHECK(entered.hp == (expected > entered.maxHp ? entered.maxHp : expected));
            CHECK(entered.nodes[node].cleared);
            CHECK(!entered.reward.pending);
            CHECK(adventure.MakeBattleConfig().enemyCount == 0);
            continue;
        }

        if (entered.nodes[node].kind == static_cast<std::uint8_t>(NodeKind::Treasure)) {
            CHECK(entered.reward.pending);
            CHECK(entered.reward.kind == RewardKind::Relic);

            const std::uint8_t relicsBefore = entered.relicCount;
            CHECK(adventure.ChooseReward(0).code == RunCode::Ok);
            CHECK(adventure.State().relicCount == relicsBefore + 1);
            continue;
        }

        // 战斗节点：用冒险给的配置真打一场，随机态接着冒险的往下走
        const BattleConfig config = adventure.MakeBattleConfig();
        CHECK(config.playerCount == 1);
        CHECK(config.enemyCount == entered.nodes[node].encounter.enemyCount);
        CHECK(config.enemyCount >= 1 && config.enemyCount <= kMaxEncounterEnemies);
        for (std::uint8_t e = 0; e < config.enemyCount; ++e) {
            CHECK(config.enemyIds[e] == entered.nodes[node].encounter.enemyIds[e]);
        }
        CHECK(config.players[0].hp == entered.hp);                // 血量跨战斗继承
        CHECK(config.players[0].deckCount == entered.deckCount);  // 牌组继承
        CHECK(config.players[0].relicCount == entered.relicCount);

        BattleState final{};
        if (!PlayBattle(config, entered.rngState, final)) {
            return result;
        }
        ++result.battles;

        CHECK(adventure.ApplyBattleResult(final).code == RunCode::Ok);

        const RunState& applied = adventure.State();
        CHECK(applied.hp == final.actors[kPlayerActorBase].hp);  // 血量回写

        if (applied.outcome == RunOutcome::Defeat) {
            CHECK(final.outcome == Outcome::Defeat);
            CHECK(applied.hp == 0);
            CHECK(applied.currentNode == node);         // 就倒在刚打完的这个节点
            CHECK(!applied.nodes[node].cleared);        // 没打下来的节点不能标完成
            CHECK(applied.stats.battlesWon == result.battles - 1);  // 赢了几场就是几场
            result.outcome = RunOutcome::Defeat;
            result.finished = true;
            return result;
        }

        CHECK(final.outcome == Outcome::Victory);

        if (applied.nodes[node].kind == static_cast<std::uint8_t>(NodeKind::Battle)) {
            // 普通战斗胜利后必须有一手三选一，选完才能继续
            CHECK(applied.reward.pending);
            CHECK(applied.reward.kind == RewardKind::Card);

            const std::uint16_t deckBefore = applied.deckCount;
            CHECK(adventure.ChooseReward(0).code == RunCode::Ok);
            CHECK(adventure.State().deckCount == deckBefore + 1);
        } else {
            // 首领胜利直接通关，不再发奖励
            CHECK(!applied.reward.pending);
            CHECK(applied.outcome == RunOutcome::Victory);
        }
    }

    const RunState& done = adventure.State();
    CHECK(done.outcome == RunOutcome::Victory);
    CHECK(done.currentNode == 12);
    CHECK(done.nodes[12].cleared);
    CHECK(done.stats.battlesWon == 7);
    CHECK(done.stats.roundsPlayed > 0);
    CHECK(done.relicCount == 2);          // 1 件初始 + 本图唯一宝箱
    CHECK(done.deckCount == 16);          // 10 张初始 + 六场小战斗各 1 张
    result.outcome = done.outcome;
    result.finished = true;
    return result;
}

}  // namespace

void Test_Chapter_ClearRun() {
    // 四个角色都用固定种子真打一整章，必须走到终局（通关或倒在首领），
    // 中途每一场都是真的 World，不是造出来的战果。
    //
    // 现状（12-14，种子 12345，下面的固定策略）：只有法师通关，战士 / 修女 / 守卫
    // 都倒在首领。这是单人难度与角色强度的平衡问题，不是流程问题——
    // 首领 180 血、18/10 的伤害是按双人配合调的，修女 / 守卫本身是辅助位。
    // 所以这里只要求"跑完"，"能不能赢"由下一条用例单独盯。
    for (std::uint8_t id = 0; id < kCharacterCount; ++id) {
        const ChapterResult result = PlayChapter(id, 12345u);
        CHECK(result.finished);
        CHECK(result.battles >= 1);
        CHECK(result.outcome != RunOutcome::Ongoing);
    }
}

void Test_Chapter_VictoryReachable() {
    // K1 的敌人 ID 还是占位数值，正式平衡归 K2。这里只留一条可复现的胜利链：
    // 种子13、法师、下支路，固定策略能走到 S12 并打赢当前首领。
    // B 的 K2 换正式表后要重找种子/策略并更新这条验收线。
    const ChapterResult result = PlayChapter(1, 13u);
    CHECK(result.finished);
    CHECK(result.outcome == RunOutcome::Victory);
    CHECK(result.battles == 7);
}
