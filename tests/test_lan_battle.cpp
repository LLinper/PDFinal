#include <cstdio>

#include "BattleSession.h"
#include "TestHelpers.h"

namespace {

using namespace net;
using namespace core;

BattleConfig Config() {
    // K2a 山贼仅 46 HP，双人可能首轮击倒；改用 78 HP 小Boss，
    // 保留原烟测至少进入第二轮的跨回合网络同步验收。
    auto config = tests::MakeConfig(2, 6);
    for (auto& player : config.players) {
        for (RelicId relic = 0; relic < kRelicCount && player.relicCount < kMaxRelics; ++relic) {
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
                target = kEnemyActorBase;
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
