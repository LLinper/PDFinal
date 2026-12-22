#include "TestRunner.h"
#include "core/Core.h"
#include "../core/src/AdventureInternal.h"

using namespace core;

namespace {

PlayerSetup MakeRewardPlayer(const std::uint8_t characterId,
                             const std::uint16_t deckCount) {
    PlayerSetup player{};
    player.characterId = characterId;
    player.hp = kCharacters[characterId].maxHp;
    player.deckCount = deckCount;
    const CharacterDef& character = kCharacters[characterId];
    for (std::uint16_t i = 0; i < deckCount && i < kMaxDeck; ++i) {
        player.deck[i] = character.starterDeck[i % character.starterCount];
    }
    for (std::uint16_t i = 0; i < kRelicCount; ++i) {
        if (kRelics[i].obtain == RelicObtain::Initial) {
            player.relics[player.relicCount++] = kRelics[i].id;
        }
    }
    return player;
}

bool SameOffer(const RewardChoice& a, const RewardChoice& b) {
    if (a.kind != b.kind || a.count != b.count || a.pending != b.pending) {
        return false;
    }
    for (std::uint8_t i = 0; i < a.count && i < kMaxRewardChoices; ++i) {
        if (a.kind == RewardKind::Card) {
            if (a.cards[i] != b.cards[i]) return false;
        } else if (a.relics[i] != b.relics[i]) {
            return false;
        }
    }
    return true;
}

bool EmptyOffer(const RewardChoice& offer) {
    return !offer.pending && offer.count == 0;
}

}  // namespace

void Test_Reward_CardProvider() {
    PlayerSetup player = MakeRewardPlayer(0, 10);

    // 公开入口使用正式角色表；断言通用候选不变量，池大小随 K2 扩容仍成立。
    const RewardDraw draw = DrawCardReward(player, 1u);
    CHECK(draw.code == RunCode::Ok);
    CHECK(draw.choice.kind == RewardKind::Card);
    CHECK(draw.choice.pending);
    CHECK(draw.choice.count == kMaxRewardChoices);
    CHECK(draw.nextRng != 1u);
    const CharacterDef& character = kCharacters[0];
    for (std::uint8_t i = 0; i < draw.choice.count; ++i) {
        const CardId card = draw.choice.cards[i];
        CHECK(card < kCardCount);
        bool inPool = false;
        for (std::uint8_t j = 0; j < character.poolCount; ++j) {
            if (character.pool[j] == card) inPool = true;
        }
        CHECK(inPool);
        for (std::uint8_t j = 0; j < i; ++j) {
            CHECK(draw.choice.cards[j] != card);
        }
    }

    const RewardDraw repeat = DrawCardReward(player, 1u);
    CHECK(repeat.code == RunCode::Ok);
    CHECK(repeat.nextRng == draw.nextRng);
    CHECK(SameOffer(repeat.choice, draw.choice));

    // 用显式传入的 8 张职业池验证固定种子下的洗牌结果，不依赖正式池大小。
    CharacterDef fixedPool{};
    CHECK(kCharacters[0].poolCount >= 8);
    fixedPool.poolCount = 8;
    for (std::uint8_t i = 0; i < fixedPool.poolCount; ++i) {
        fixedPool.pool[i] = kCharacters[0].pool[i];
    }
    const RewardDraw fixed = DrawCardRewardWithCharacter(player, fixedPool, 1u);
    CHECK(fixed.code == RunCode::Ok);
    CHECK(fixed.choice.pending);
    CHECK(fixed.choice.count == kMaxRewardChoices);
    CHECK(fixed.nextRng == 0x25B2331Au);
    CHECK(fixed.choice.cards[0] == fixedPool.pool[2]);
    CHECK(fixed.choice.cards[1] == fixedPool.pool[4]);
    CHECK(fixed.choice.cards[2] == fixedPool.pool[5]);

    // 39 张还会发三选一；40 张自动跳过，且不碰随机态。
    player.deckCount = kMaxDeck - 1;
    const RewardDraw nearFull = DrawCardReward(player, 9u);
    CHECK(nearFull.code == RunCode::Ok);
    CHECK(nearFull.choice.pending);
    CHECK(nearFull.choice.count == kMaxRewardChoices);
    CHECK(nearFull.nextRng != 9u);

    player.deckCount = kMaxDeck;
    const RewardDraw full = DrawCardReward(player, 0u);
    CHECK(full.code == RunCode::Ok);
    CHECK(full.choice.kind == RewardKind::Card);
    CHECK(EmptyOffer(full.choice));
    CHECK(full.nextRng == 0u);

    player.deckCount = kMaxDeck + 1;
    const RewardDraw tooMany = DrawCardReward(player, 77u);
    CHECK(tooMany.code == RunCode::InternalError);
    CHECK(EmptyOffer(tooMany.choice));
    CHECK(tooMany.nextRng == 77u);

    player = MakeRewardPlayer(0, 10);
    player.characterId = kCharacterCount;
    const RewardDraw badHero = DrawCardReward(player, 88u);
    CHECK(badHero.code == RunCode::InternalError);
    CHECK(EmptyOffer(badHero.choice));
    CHECK(badHero.nextRng == 88u);
}

void Test_Reward_RelicProvider() {
    PlayerSetup player = MakeRewardPlayer(1, 10);
    const std::uint32_t before = 12345u;
    const RewardDraw draw = DrawRelicReward(player, before);
    CHECK(draw.code == RunCode::Ok);
    CHECK(draw.choice.kind == RewardKind::Relic);
    CHECK(draw.choice.pending);
    CHECK(draw.choice.count == kMaxRewardChoices);
    CHECK(draw.nextRng != before);

    bool seen[kMaxRelicDefs]{};
    for (std::uint8_t i = 0; i < draw.choice.count; ++i) {
        const RelicId relic = draw.choice.relics[i];
        CHECK(relic < kRelicCount);
        if (relic >= kRelicCount) return;
        CHECK(kRelics[relic].obtain == RelicObtain::Treasure);
        CHECK(!seen[relic]);
        seen[relic] = true;
    }

    const RewardDraw repeat = DrawRelicReward(player, before);
    CHECK(repeat.code == RunCode::Ok);
    CHECK(repeat.nextRng == draw.nextRng);
    CHECK(SameOffer(repeat.choice, draw.choice));

    // 用独立的两件宝箱遗物表构造候选不足；不依赖正式内容表只有三件 Treasure。
    // 仍走和 DrawRelicReward 相同的校验与失败收口，不返回 1～2 件，也不推进随机态。
    const RelicDef shortRelics[] = {
        {0, RelicTiming::Passive, RelicObtain::Initial,
         {EffectVerb::DamageBonus, TargetKind::Self, DamageKind::None, 2, 0},
         "初始"},
        {1, RelicTiming::BattleStart, RelicObtain::Treasure,
         {EffectVerb::Shield, TargetKind::Self, DamageKind::None, 5, 0},
         "候选一"},
        {2, RelicTiming::CardPlayed, RelicObtain::Treasure,
         {EffectVerb::Shield, TargetKind::Self, DamageKind::None, 1, 0},
         "候选二"},
    };
    PlayerSetup shortPlayer{};
    shortPlayer.characterId = 0;
    shortPlayer.hp = kCharacters[0].maxHp;
    shortPlayer.relicCount = 1;
    shortPlayer.relics[0] = 0;
    const RewardDraw shortPool = DrawRelicRewardWithTable(
        shortRelics, 3, shortPlayer, 50u);
    CHECK(shortPool.code == RunCode::InternalError);
    CHECK(EmptyOffer(shortPool.choice));
    CHECK(shortPool.nextRng == 50u);

    // 槽满不是自动跳过；本接口只对满牌组自动跳过。
    PlayerSetup fullSlots = MakeRewardPlayer(0, 10);
    fullSlots.relics[fullSlots.relicCount++] = 1;
    fullSlots.relics[fullSlots.relicCount++] = 2;
    fullSlots.relics[fullSlots.relicCount++] = 3;
    CHECK(fullSlots.relicCount == kMaxRelics);
    const RewardDraw noSlots = DrawRelicReward(fullSlots, 0u);
    CHECK(noSlots.code == RunCode::InternalError);
    CHECK(EmptyOffer(noSlots.choice));
    CHECK(noSlots.nextRng == 0u);

    PlayerSetup badRelic = MakeRewardPlayer(0, 10);
    ++badRelic.relicCount;
    badRelic.relics[badRelic.relicCount - 1] = badRelic.relics[0];
    const RewardDraw duplicate = DrawRelicReward(badRelic, 60u);
    CHECK(duplicate.code == RunCode::InternalError);
    CHECK(duplicate.nextRng == 60u);

    badRelic = MakeRewardPlayer(0, 10);
    ++badRelic.relicCount;
    badRelic.relics[badRelic.relicCount - 1] = kRelicCount;
    const RewardDraw unknown = DrawRelicReward(badRelic, 70u);
    CHECK(unknown.code == RunCode::InternalError);
    CHECK(unknown.nextRng == 70u);
}

void Test_Reward_TeamProvider() {
    PlayerSetup players[2] = {
        MakeRewardPlayer(0, 10),
        MakeRewardPlayer(1, 10),
    };
    players[0].hp = 0;  // 倒下者不影响奖励候选生成

    const RewardDraw first = DrawCardReward(players[0], 12345u);
    CHECK(first.code == RunCode::Ok);
    const RewardDraw second = DrawCardReward(players[1], first.nextRng);
    CHECK(second.code == RunCode::Ok);
    const TeamRewardDraw team =
        DrawTeamRewards(RewardKind::Card, players, 2, 12345u);
    CHECK(team.code == RunCode::Ok);
    CHECK(SameOffer(team.offers[0], first.choice));
    CHECK(SameOffer(team.offers[1], second.choice));
    CHECK(team.nextRng == second.nextRng);
    CHECK(team.nextRng != 12345u);

    const RewardDraw relicFirst = DrawRelicReward(players[0], 777u);
    const RewardDraw relicSecond =
        DrawRelicReward(players[1], relicFirst.nextRng);
    const TeamRewardDraw treasure =
        DrawTeamRewards(RewardKind::Relic, players, 2, 777u);
    CHECK(treasure.code == RunCode::Ok);
    CHECK(SameOffer(treasure.offers[0], relicFirst.choice));
    CHECK(SameOffer(treasure.offers[1], relicSecond.choice));
    CHECK(treasure.nextRng == relicSecond.nextRng);
    CHECK(treasure.nextRng != 777u);

    // 只有 0 号满牌组：0 号自动跳过且不耗 RNG，1 号从原状态开始抽。
    players[0].deckCount = kMaxDeck;
    const RewardDraw skipped = DrawCardReward(players[0], 12345u);
    CHECK(skipped.code == RunCode::Ok);
    CHECK(EmptyOffer(skipped.choice));
    CHECK(skipped.nextRng == 12345u);
    const TeamRewardDraw mixed =
        DrawTeamRewards(RewardKind::Card, players, 2, 12345u);
    const RewardDraw onlySecond = DrawCardReward(players[1], 12345u);
    CHECK(mixed.code == RunCode::Ok);
    CHECK(EmptyOffer(mixed.offers[0]));
    CHECK(SameOffer(mixed.offers[1], onlySecond.choice));
    CHECK(mixed.nextRng == onlySecond.nextRng);

    // 两人都满：整批成功但没有任何候选，RNG 完全不动。
    players[1].deckCount = kMaxDeck;
    const TeamRewardDraw allSkipped =
        DrawTeamRewards(RewardKind::Card, players, 2, 0u);
    CHECK(allSkipped.code == RunCode::Ok);
    CHECK(EmptyOffer(allSkipped.offers[0]));
    CHECK(EmptyOffer(allSkipped.offers[1]));
    CHECK(allSkipped.nextRng == 0u);
}

void Test_Reward_TeamErrors() {
    PlayerSetup players[2] = {
        MakeRewardPlayer(0, 10),
        MakeRewardPlayer(1, 10),
    };

    // 1 号角色非法：0 号虽然本可生成，整批仍返回零候选与原 RNG。
    players[1].characterId = kCharacterCount;
    {
        const TeamRewardDraw bad =
            DrawTeamRewards(RewardKind::Card, players, 2, 314u);
        CHECK(bad.code == RunCode::InternalError);
        CHECK(bad.nextRng == 314u);
        for (std::uint8_t i = 0; i < kMaxPlayers; ++i) {
            CHECK(EmptyOffer(bad.offers[i]));
        }
    }

    players[1] = MakeRewardPlayer(1, 10);
    players[0].relicCount = 2;
    players[0].relics[1] = players[0].relics[0];
    const TeamRewardDraw badRelic =
        DrawTeamRewards(RewardKind::Relic, players, 2, 271u);
    CHECK(badRelic.code == RunCode::InternalError);
    CHECK(badRelic.nextRng == 271u);
    for (std::uint8_t i = 0; i < kMaxPlayers; ++i) {
        CHECK(EmptyOffer(badRelic.offers[i]));
    }

    const TeamRewardDraw nullPlayers =
        DrawTeamRewards(RewardKind::Card, nullptr, 2, 1u);
    CHECK(nullPlayers.code == RunCode::InternalError);
    CHECK(nullPlayers.nextRng == 1u);

    players[0] = MakeRewardPlayer(0, 10);
    players[1] = MakeRewardPlayer(1, 10);
    CHECK(DrawTeamRewards(RewardKind::Card, players, 0, 2u).code ==
          RunCode::InternalError);
    CHECK(DrawTeamRewards(RewardKind::Card, players, 3, 2u).code ==
          RunCode::InternalError);
    CHECK(DrawTeamRewards(static_cast<RewardKind>(255), players, 2, 2u).code ==
          RunCode::InternalError);
}
