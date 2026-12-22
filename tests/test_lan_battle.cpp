#include <cstdio>
#include <algorithm>

#include "BattleSession.h"
#include "TestHelpers.h"

namespace {

using namespace net;
using namespace core;

BattleConfig Config() {
    auto config = tests::MakeConfig(2, 0);
    for (auto& player : config.players) {
        for (RelicId relic = 0; relic < kRelicCount; ++relic) {
            player.relics[player.relicCount++] = relic;
        }
    }
    return config;
}

bool PrintSnapshot(const World& world) {
    const auto snapshot = world.Save();
    const auto frame = EncodeMessage(0, BattleStart{0, snapshot});
    if (!frame) {
        return false;
    }
    std::printf("round=%u checksum=%08x payload=", static_cast<unsigned>(world.State().round),
                static_cast<unsigned>(snapshot.checksum));
    for (auto byte : frame->payload) {
        std::printf("%02x", static_cast<unsigned>(byte));
    }
    std::printf("\n");
    return true;
}

Command Choose(const BattleState& state, ActorId actor) {
    const auto& player = state.actors[actor];
    for (std::uint8_t i = 0; i < player.handCount; ++i) {
        const auto& card = kCards[player.hand[i]];
        if (!IsAttackCard(card) || card.cost > player.energy) {
            continue;
        }
        ActorId target = kNoActor;
        for (std::uint8_t j = 0; j < card.effectCount; ++j) {
            if (card.effects[j].target == TargetKind::SingleEnemy) {
                for (ActorId id=kEnemyActorBase; id<kEnemyActorBase+state.enemyCount; ++id) {
                    if (state.actors[id].hp > 0) { target = id; break; }
                }
            }
        }
        return {Verb::PlayCard, actor, i, target, state.round};
    }
    return {Verb::EndTurn, actor, 0, kNoActor, state.round};
}

int RunBattle(BattleSession& session) {
    const auto& world = session.World();
    if (!PrintSnapshot(world)) {
        return 1;
    }
    unsigned steps = 0;
    unsigned eventCount = 0;
    while (world.State().outcome == Outcome::Ongoing && steps < 100) {
        const auto& state = world.State();
        const ActorId turn = state.actors[0].hasEndedTurn ? 1 : 0;
        BattleTick tick;
        if (turn == session.LocalActor()) {
            tick = session.Submit(Choose(state, turn));
        }
        if (tick.error == LanError::None && !tick.code) {
            const auto deadline = LanClock::now() + kHandshakeTimeout;
            tick = session.Poll(deadline);
        }
        if (tick.error != LanError::None || tick.code != StepCode::Ok ||
            !tick.appliedEvents || tick.appliedEvents->empty() || !PrintSnapshot(world)) {
            std::fprintf(stderr, "Battle sync failed at step %u (LAN %d).\n",
                         steps, static_cast<int>(tick.error));
            return 1;
        }
        ++steps;
        eventCount += static_cast<unsigned>(tick.appliedEvents->size());
    }
    const auto outcome = world.State().outcome;
    std::printf("result=%s steps=%u events=%u\n",
                outcome == Outcome::Victory ? "victory" : "incomplete", steps, eventCount);
    return outcome == Outcome::Victory && world.State().round >= 2 ? 0 : 1;
}

}  // namespace

int RunLanBattle(bool hosting, const char* address, std::uint16_t port, bool disconnect) {
    BattleSession session;
    LanError error;
    if (hosting) {
        error = session.Listen(port, Config(), 20261213u, true);
        if (error == LanError::None) {
            std::printf("listening=%u\n", static_cast<unsigned>(session.LocalPort()));
            std::fflush(stdout);
            error = session.AcceptGuest(LanClock::now() + kHandshakeTimeout);
        }
    } else {
        error = session.Join(address, port);
    }
    if (error != LanError::None) {
        std::fprintf(stderr, "Battle handshake failed (%d).\n", static_cast<int>(error));
        return 1;
    }
    if (disconnect) {
        if (hosting && session.Poll(LanClock::now() + kHandshakeTimeout).error != LanError::Disconnected) {
            return 1;
        }
        std::printf("disconnected\n");
        return 0;
    }
    return RunBattle(session);
}

// Two independent processes, one real TCP connection, real World::Step in all five fights.
// Use low-cost decks to isolate transport from the placeholder encounters' balance.
int RunLanChapter(bool hosting, const char* address, std::uint16_t port, int dropStage) {
    const bool lose = dropStage == -2;
    BattleSession session;
    LanError error;
    if (hosting) {
        auto cfg = tests::MakeConfig(2);
        for (int i=0; i<2; ++i) {
            auto& p = cfg.players[i];
            if (lose) p.hp = 1;
            std::fill_n(p.deck,p.deckCount,static_cast<CardId>(i ? 9 : 0));
            for (RelicId id=0; id<kRelicCount; ++id)
                if (kRelics[id].obtain == RelicObtain::Initial) p.relics[p.relicCount++] = id;
        }
        error = session.ListenChapter(port,cfg,5,DealChapterRewards,true);
        if (error == LanError::None) {
            std::printf("listening=%u\n",unsigned(session.LocalPort()));
            std::fflush(stdout);
            error = session.AcceptGuest(LanClock::now()+kHandshakeTimeout);
        }
    } else error = session.Join(address,port);
    if (error != LanError::None || !session.Chapter()) return 1;
    const auto me = session.LocalActor();
    int previous = -1;
    for (int attempt=0; attempt<800; ++attempt) {
        const auto& room = *session.Chapter();
        const auto& state = session.World().State();
        const int phase = room.node*10 + static_cast<int>(room.stage);
        if (phase != previous) {
            std::printf("node=%u phase=%u checksum=%08x hp=%d,%d rounds=%u\n",
                unsigned(room.node),unsigned(room.stage),unsigned(session.World().Save().checksum),
                room.members[0].setup.hp,room.members[1].setup.hp,unsigned(room.rounds));
            previous = phase;
        }
        if (room.stage == Stage::Final) {
            const bool expected = lose ? room.node == 0 && room.outcome == Outcome::Defeat
                                       : room.node == 6 && room.outcome == Outcome::Victory;
            return expected ? 0 : 1;
        }
        if (dropStage == static_cast<int>(room.stage)) {
            if (hosting && session.Poll(LanClock::now()+kHandshakeTimeout).error != LanError::Disconnected)
                return 1;
            std::puts("disconnected");
            return 0;
        }
        const auto& member = room.members[me];
        if (!session.Pending()) {
            if (room.stage == Stage::Reward && member.offer.pending) {
                const auto action = me == 1 && room.node != 2 ? ChapterAction::Skip : ChapterAction::Choose;
                ChapterInput input{room.node,action,static_cast<std::uint8_t>(room.node == 2 ? 2 : 0)};
                if (session.Choose(input) != LanError::None || session.Choose(input) != LanError::Rejected)
                    return 1;
                continue;
            }
            if (room.stage == Stage::Ready && !member.ready) {
                if (session.Choose({room.node,ChapterAction::Ready}) != LanError::None) return 1;
                continue;
            }
            if (room.stage == Stage::Battle && state.outcome == Outcome::Ongoing &&
                me == (state.actors[0].hasEndedTurn || state.actors[0].hp <= 0 ? 1 : 0)) {
                auto tick = session.Submit(lose ? Command{Verb::EndTurn,me} : Choose(state,me));
                if (tick.error != LanError::None || (tick.code && *tick.code != StepCode::Ok)) return 1;
                continue;
            }
        }
        const auto tick = session.Poll(LanClock::now()+kHandshakeTimeout);
        if (tick.error != LanError::None || (tick.code && *tick.code != StepCode::Ok) ||
            (!tick.code && session.Revision() == 0)) {
            std::fprintf(stderr,"chapter poll failed at phase %d error=%d\n",phase,int(tick.error));
            return 1;
        }
    }
    return 1;
}
