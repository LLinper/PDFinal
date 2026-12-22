#include "TestHelpers.h"
#include "LanChapter.h"

#include <algorithm>

void Test_Lan_Chapter() {
    using namespace net;
    using namespace core;
    auto chapter = LanChapter::Start(tests::MakeConfig(2), 5);
    CHECK(chapter.has_value());
    if (!chapter) return;
    auto& room = *chapter;
    const auto& state = room.State();
    const auto& first = state.members[0].setup;
    const auto& second = state.members[1].setup;
    const int deck = first.deckCount;
    const int enemies[] = {1,2,0,1,3,0,1};
    for (std::uint8_t node = 0; node <= 6; ++node) {
        CHECK(state.node == node);
        CHECK(!room.Apply(0, {node,ChapterAction::Choose,0}));
        const auto config = room.Battle();
        CHECK(config.has_value() == (enemies[node] != 0));
        if (config) {
            CHECK(config->enemyCount == enemies[node]);
            const auto world = World::Create(*config, state.rngState);
            CHECK(world.IsValid());
            if (!world.IsValid()) return;
            auto result = world.State();
            CHECK(!room.Complete(result));
            // Isolate stage transitions with terminal fixtures, not a combat playthrough.
            result.outcome = Outcome::Victory;
            for (int i=0; i<result.enemyCount; ++i) result.actors[kEnemyActorBase+i].hp = 0;
            if (node == 4) result.actors[1].hp = 0;
            CHECK(room.Complete(result));
            CHECK(!room.Complete(result));
        }
        if (node == 6) break;
        if (node == 5) {
            CHECK(second.hp == 2*OneSeventhRecovery(kCharacters[1].maxHp));
            CHECK(first.hp == kCharacters[0].maxHp);
        } else {
            CHECK(state.stage == Stage::Deal);
            std::array<RewardChoice,2> offers{};
            for (int i=0; i<2; ++i) {
                auto& offer = offers[i];
                offer.pending = true;
                if (node == 2) {
                    offer.kind = RewardKind::Relic;
                    for (RelicId id=0; id<kRelicCount && offer.count<3; ++id)
                        if (kRelics[id].obtain == RelicObtain::Treasure) offer.relics[offer.count++] = id;
                } else {
                    offer.count = 3;
                    std::copy_n(kCharacters[i].pool,3,offer.cards);
                }
            }
            auto bad = offers;
            bad[1].count = 2;
            CHECK(!room.Deal(bad, 0));
            CHECK(state.stage == Stage::Deal);
            CHECK(room.Deal(offers, 42));
            CHECK(state.rngState == 42);
            CHECK(!room.Apply(2,{node,ChapterAction::Skip}));
            CHECK(!room.Apply(0,{node,ChapterAction::Choose,3}));
            CHECK(room.Apply(0,{node,ChapterAction::Choose,1}));
            CHECK(!room.Apply(0,{node,ChapterAction::Skip}));
            CHECK(!room.Apply(0,{node,ChapterAction::Ready}));
            CHECK(room.Apply(1,{node,ChapterAction::Skip}));
            CHECK(state.members[1].pick == Pick::Skipped);
            if (node == 4) CHECK(second.hp == OneSeventhRecovery(kCharacters[1].maxHp));
        }
        CHECK(state.stage == Stage::Ready);
        CHECK(room.Apply(1,{node,ChapterAction::Ready}));
        CHECK(!room.Apply(1,{node,ChapterAction::Ready}));
        CHECK(state.node == node);
        CHECK(room.Apply(0,{node,ChapterAction::Ready}));
        CHECK(!room.Apply(0,{node,ChapterAction::Ready}));
    }
    CHECK(state.stage == Stage::Final);
    CHECK(state.outcome == Outcome::Victory);
    CHECK(!room.Apply(0,{6,ChapterAction::Ready}));
    CHECK(first.deckCount == deck+4);
    CHECK(first.relicCount == 1);
    CHECK(second.relicCount == 0);
    CHECK(second.deckCount == kCharacters[1].starterCount);

    auto full = tests::MakeConfig(2);
    for (int i=0; i<2; ++i) {
        auto& player = full.players[i];
        while (player.deckCount < kMaxDeck) player.deck[player.deckCount++] = player.deck[0];
    }
    auto capped = LanChapter::Start(full,9);
    CHECK(capped.has_value());
    if (capped) {
        auto won = World::Create(full,9).State();
        won.outcome = Outcome::Victory;
        won.actors[kEnemyActorBase].hp = 0;
        CHECK(capped->Complete(won));
        CHECK(capped->Deal({},won.rngState));
        CHECK(capped->State().stage == Stage::Ready);
        CHECK(capped->State().members[0].pick == Pick::Skipped);
    }

    auto loss = LanChapter::Start(tests::MakeConfig(2), 6);
    if (!loss) { CHECK(false); return; }
    auto result = World::Create(tests::MakeConfig(2),6).State();
    result.actors[0].hp = result.actors[1].hp = 0;
    result.outcome = Outcome::Defeat;
    CHECK(loss->Complete(result));
    CHECK(loss->State().stage == Stage::Final);
    CHECK(loss->State().members[0].setup.hp == 0);
}
