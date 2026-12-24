#include "TestHelpers.h"
#include "ProtocolMessage.h"

#include <algorithm>

void Test_Lan_Chapter() {
    using namespace net;
    using namespace core;
    const auto lobby = MakeLanBattle();
    CHECK(lobby.playerCount == 2);
    for (int i=0; i<2; ++i) {
        const auto& p = lobby.players[i];
        const auto& hero = kCharacters[i];
        CHECK(p.characterId == i && p.deckCount == hero.starterCount);
        CHECK(std::equal(hero.starterDeck,hero.starterDeck+hero.starterCount,p.deck));
        CHECK(p.relicCount == 1 && p.relics[0] == 0);
    }
    CHECK(!ChapterEncounter(2) && !ChapterEncounter(5) && !ChapterEncounter(7));
    auto chapter = LanChapter::Start(tests::MakeConfig(2), 5);
    CHECK(chapter.has_value());
    if (!chapter) return;
    auto& room = *chapter;
    const auto& state = room.State();
    const auto& first = state.members[0].setup;
    const auto& second = state.members[1].setup;
    const int deck = first.deckCount;
    std::uint32_t serial = 1;
    const int enemies[] = {1,2,0,1,3,0,1};
    for (std::uint8_t node = 0; node <= 6; ++node) {
        CHECK(state.node == node);
        CHECK(!room.Apply(0, {node,ChapterAction::Choose,0}));
        const auto config = room.Battle();
        CHECK(config.has_value() == (enemies[node] != 0));
        if (config) {
            CHECK(config->enemyCount == enemies[node]);
            // Each column names the source solo node for that enemy seat.
            constexpr int source[7][3] = {{0},{1,2},{},{5},{8,8,8},{},{12}};
            for (int i=0; i<enemies[node]; ++i) {
                const auto& group = kChapters[0].nodes[source[node][i]].encounter;
                CHECK(config->enemyIds[i] == group.enemyIds[node == 4 ? i : 0]);
            }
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
            const auto before = state.rngState;
            const auto draw = node == 2 ? DrawRelicReward : DrawCardReward;
            const auto a = draw(first, before);
            const auto b = draw(second, a.nextRng);
            CHECK(a.code == RunCode::Ok && b.code == RunCode::Ok);
            std::array<RewardChoice,2> bad{a.choice,b.choice};
            bad[1].count = 2;
            CHECK(!room.Deal(bad, 0));
            CHECK(state.stage == Stage::Deal && state.rngState == before);
            CHECK(DealChapterRewards(room));
            CHECK(state.stage == Stage::Reward);
            CHECK(!DealChapterRewards(room));
            CHECK(state.rngState == b.nextRng);
            for (int i=0; i<2; ++i) {
                const auto& offer = state.members[i].offer;
                const auto& expected = i == 0 ? a.choice : b.choice;
                CHECK(offer.pending && offer.count == kMaxRewardChoices);
                CHECK(offer.kind == expected.kind);
                for (int j=0; j<kMaxRewardChoices; ++j) {
                    if (node == 2) CHECK(offer.relics[j] == expected.relics[j]);
                    else CHECK(offer.cards[j] == expected.cards[j]);
                }
            }
            CHECK(!room.Apply(2,{node,ChapterAction::Skip}));
            CHECK(!room.Apply(0,{node,ChapterAction::Choose,3}));
            CHECK(room.Apply(0,{node,ChapterAction::Choose,1}));
            CHECK(!room.Apply(0,{node,ChapterAction::Skip}));
            CHECK(!room.Apply(0,{node,ChapterAction::Ready}));
            CHECK(state.rngState == b.nextRng);
            const ChapterInput skip{node,ChapterAction::Skip};
            CHECK(!room.ApplyGuest(skip,serial-1));
            CHECK(!room.ApplyGuest(skip,serial+1));
            CHECK(room.ApplyGuest(skip,serial));
            CHECK(!room.ApplyGuest(skip,serial));
            CHECK(!room.ApplyGuest({node,ChapterAction::Ready},serial));
            ++serial;
            CHECK(state.members[1].pick == Pick::Skipped);
            CHECK(state.rngState == b.nextRng);
            if (node == 2) CHECK(first.relicCount && first.relics[first.relicCount-1] == a.choice.relics[1]);
            else CHECK(first.deck[first.deckCount-1] == a.choice.cards[1]);
            if (node == 4) CHECK(second.hp == OneSeventhRecovery(kCharacters[1].maxHp));
        }
        CHECK(state.stage == Stage::Ready);
        const auto readyRng = state.rngState;
        CHECK(room.ApplyGuest({node,ChapterAction::Ready},serial));
        CHECK(!room.Apply(1,{node,ChapterAction::Ready}));
        CHECK(state.node == node);
        CHECK(room.Apply(0,{node,ChapterAction::Ready}));
        CHECK(!room.ApplyGuest({node,ChapterAction::Ready},serial));
        ++serial;
        CHECK(!room.Apply(0,{node,ChapterAction::Ready}));
        CHECK(state.rngState == readyRng);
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
        CHECK(DealChapterRewards(*capped));
        CHECK(capped->State().rngState == won.rngState);
        CHECK(capped->State().members[1].pick == Pick::Skipped);
        CHECK(capped->State().stage == Stage::Ready);
        CHECK(capped->State().members[0].pick == Pick::Skipped);
    }

    // A full host deck must leave the first draw for the guest.
    full.players[1] = tests::MakeConfig(2).players[1];
    auto mixed = LanChapter::Start(full,9);
    CHECK(mixed.has_value());
    if (mixed) {
        auto won = World::Create(full,9).State();
        won.outcome = Outcome::Victory;
        won.actors[kEnemyActorBase].hp = 0;
        CHECK(mixed->Complete(won));
        const auto guest = DrawCardReward(full.players[1],won.rngState);
        CHECK(DealChapterRewards(*mixed));
        const auto& rewards = mixed->State();
        CHECK(rewards.stage == Stage::Reward);
        CHECK(rewards.members[0].pick == Pick::Skipped);
        CHECK(rewards.members[1].offer.pending);
        CHECK(rewards.rngState == guest.nextRng);
        for (int j=0; j<kMaxRewardChoices; ++j)
            CHECK(rewards.members[1].offer.cards[j] == guest.choice.cards[j]);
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

void Test_Lan_ChapterWire() {
    using namespace net;
    const auto request = EncodeMessage(7,ChapterRequest{{2,ChapterAction::Choose,1},0x01020304u});
    CHECK(request.has_value());
    if (!request) return;
    CHECK(request->payload == std::vector<std::uint8_t>({2,0,1,4,3,2,1}));
    const auto decodedPick = DecodeMessage(*request);
    CHECK(decodedPick.message && std::get<ChapterRequest>(*decodedPick.message).serial == 0x01020304u);
    CHECK(!EncodeMessage(0,ChapterRequest{{2,ChapterAction::Skip},0}));
    auto old = *request;
    old.payload.resize(3);
    CHECK(!DecodeMessage(old).message);
    CHECK(!EncodeMessage(0,ChapterRequest{{6,ChapterAction::Ready},1}));
    CHECK(!EncodeMessage(0,ChapterRequest{{0,ChapterAction::Skip,1},1}));
    auto invalid = *request;
    invalid.payload[1] = 255;
    CHECK(DecodeMessage(invalid).error == PayloadError::InvalidField);
    invalid = *request;
    invalid.payload[2] = 3;
    CHECK(DecodeMessage(invalid).error == PayloadError::InvalidField);

    auto cfg = tests::MakeConfig(2);
    auto start = LanChapter::Start(cfg,7);
    CHECK(start.has_value());
    if (!start) return;
    ChapterSync opening{0,start->State(),core::World::Create(cfg,7).Save()};
    auto packet = EncodeMessage(0,opening);
    CHECK(packet.has_value());
    if (!packet) return;
    CHECK(DecodeMessage(*packet).message.has_value());
    // A valid World with the wrong enemy must not pass as the opening encounter.
    auto wrong = opening;
    auto other = cfg;
    other.enemyIds[0] = 1;
    auto world = core::World::Create(other,7);
    CHECK(world.IsValid());
    wrong.battle = world.Save();
    CHECK(!EncodeMessage(0,wrong));
    opening.battle->checksum ^= 1;
    CHECK(!EncodeMessage(0,opening));

    ChapterSync sync{1,start->State(),std::nullopt};
    sync.state.stage = Stage::Reward;
    for (auto& m : sync.state.members) {
        m.offer.pending = true;
        m.offer.count = 3;
        std::copy_n(core::kCharacters[m.setup.characterId].pool,3,m.offer.cards);
    }
    auto frame = EncodeMessage(1,sync);
    CHECK(frame.has_value());
    if (!frame) return;
    auto decoded = DecodeMessage(*frame);
    CHECK(decoded.message.has_value());
    if (!decoded.message) return;
    const auto& copy = std::get<ChapterSync>(*decoded.message);
    CHECK(copy.state.members[0].offer.count == 0);
    CHECK(copy.state.members[0].setup.deckCount == 0);
    CHECK(copy.state.members[1].offer.cards[1] == sync.state.members[1].offer.cards[1]);
    sync.state.members[0].offer.cards[1] = 99;
    sync.state.rngState = 123;
    auto hidden = EncodeMessage(1,sync);
    CHECK(hidden && hidden->payload == frame->payload);
    for (std::size_t i=0; i<frame->payload.size(); ++i) {
        auto shorter = *frame;
        shorter.payload.resize(i);
        CHECK(!DecodeMessage(shorter).message);
    }
    frame->payload.push_back(0);
    CHECK(DecodeMessage(*frame).error == PayloadError::TrailingBytes);
    auto& guest = sync.state.members[1];
    guest.offer.cards[1] = guest.offer.cards[0];
    CHECK(!EncodeMessage(0,sync));
    sync.state.stage = Stage::Deal;
    CHECK(!EncodeMessage(0,sync));
}
