#include "TestRunner.h"

#include <limits>
#include <utility>

#include "ProtocolMessage.h"

namespace {

using namespace core;
using namespace net;

template <typename T>
void CheckWirePayload(const T& value, const std::vector<std::uint8_t>& expected) {
    auto frame = EncodeMessage(0x01020304u, Message{value});
    CHECK(frame.has_value());
    if (!frame) {
        return;
    }
    CHECK(frame->type == T::type);
    CHECK(frame->sequence == 0x01020304u);
    CHECK(frame->payload == expected);
    const auto result = DecodeMessage(*frame);
    CHECK(result.error == PayloadError::None);
    CHECK(result.message && std::holds_alternative<T>(*result.message));
    if (result.message) {
        const auto reencoded = EncodeMessage(frame->sequence, *result.message);
        CHECK(reencoded && reencoded->payload == expected);
    }
}

Snapshot SnapshotFixture() {
    BattleConfig config;
    config.playerCount = 2;
    config.enemyCount = 1;
    config.enemyIds[0] = 2;
    for (std::uint8_t player = 0; player < config.playerCount; ++player) {
        auto& setup = config.players[player];
        setup.characterId = player;
        setup.deck[0] = player == 0 ? 0 : 8;
        setup.deckCount = 1;
    }
    const World world = World::Create(config, 0x10203040u);
    CHECK(world.IsValid());
    Snapshot snapshot = world.Save();
    auto& actor = snapshot.state.actors[1];
    actor.hp = 43;
    actor.shield = 5;
    actor.hand[0] = 8;
    actor.handCount = 1;
    actor.discard[0] = 9;
    actor.discardCount = 1;
    actor.relics[0] = 2;
    actor.relicCount = 1;
    actor.status[0].layers = 3;
    actor.hasEndedTurn = true;
    auto& enemy = snapshot.state.actors[kEnemyActorBase];
    enemy.enemyPhaseTwo = true;
    enemy.enemyScriptIndex = 4;
    enemy.intentTarget = 1;
    snapshot.checksum = SnapshotChecksum(snapshot.state);
    return snapshot;
}

void CheckDecodeError(const Frame& frame, PayloadError expected) {
    const auto result = DecodeMessage(frame);
    CHECK(result.error == expected);
    CHECK(!result.message.has_value());
}

}  // namespace

void Test_Protocol_HandshakePayloads() {
    CheckWirePayload(net::Hello{}, {});
    CheckWirePayload(net::HelloAck{1, true}, {1, 1});
    CheckWirePayload(net::HelloAck{core::kNoActor, false}, {0xff, 0});
    CheckWirePayload(net::Ready{true}, {1});
    CheckWirePayload(net::Ready{false}, {0});
    CheckDecodeError(Frame{MessageType::Hello, 1, {0}}, PayloadError::TrailingBytes);
    CheckDecodeError(Frame{MessageType::Ready, 1, {2}}, PayloadError::InvalidField);
    CheckDecodeError(Frame{MessageType::Ready, 1, {}}, PayloadError::Truncated);
    CheckDecodeError(Frame{MessageType::HelloAck, 1, {1, 0xff}}, PayloadError::InvalidField);
}

void Test_Protocol_RequestPayload() {
    const net::Request input{0x04030201u, {core::Verb::PlayCard, 1, 2, 4, 0x1234}};
    CheckWirePayload(input, {1, 2, 3, 4, 0, 1, 2, 4, 0x34, 0x12});

    auto frame = net::EncodeMessage(9, net::Message{input});
    CHECK(frame.has_value());
    if (!frame) {
        return;
    }

    frame->payload[8] = 0;
    frame->payload[9] = 0;
    CheckDecodeError(*frame, PayloadError::InvalidField);
    frame->payload.pop_back();
    CheckDecodeError(*frame, PayloadError::Truncated);

    auto invalid = input;
    invalid.command.round = 0;
    CHECK(!net::EncodeMessage(9, net::Message{invalid}));
    invalid = input;
    invalid.requestId = 0;
    CHECK(!net::EncodeMessage(9, net::Message{invalid}));
}

void Test_Protocol_BattleStartPayload() {
    const net::BattleStart input{0x76543210u, SnapshotFixture()};
    const auto frame = net::EncodeMessage(4, net::Message{input});
    CHECK(frame.has_value());
    if (!frame) {
        return;
    }
    const auto bytes = net::EncodeFrame(*frame);
    CHECK(bytes.has_value());
    if (!bytes) {
        return;
    }

    std::vector<Frame> frames;
    FrameDecoder decoder;
    const std::size_t split = net::kFrameHeaderSize + 4;
    CHECK(decoder.Feed(bytes->data(), split, frames) == net::FrameError::None);
    CHECK(frames.empty());
    CHECK(decoder.Feed(bytes->data() + split, bytes->size() - split, frames) ==
          net::FrameError::None);
    CHECK(frames.size() == 1);
    if (frames.size() != 1) {
        return;
    }
    const auto output = net::DecodeMessage(frames.front());
    CHECK(output.error == net::PayloadError::None);
    const auto* start = output.message ? std::get_if<net::BattleStart>(&*output.message) : nullptr;
    CHECK(start != nullptr);
    if (!start) {
        return;
    }

    CHECK(start->stateVersion == input.stateVersion);
    core::World restored;
    CHECK(restored.Load(start->snapshot));
    CHECK(restored.State().actors[1].hp == 43);
    CHECK(restored.State().actors[1].hand[0] == 8);
    CHECK(restored.State().actors[1].status[0].layers == 3);
    CHECK(restored.State().actors[core::kEnemyActorBase].intentTarget == 1);
    CHECK(restored.Save().checksum == input.snapshot.checksum);

    auto sameState = input;
    sameState.snapshot.state.actors[3].hp = 9;  // Unused slot, omitted from the wire.
    sameState.snapshot.state.actors[1].hand[1] = 63;  // Outside handCount.
    const auto sameFrame = net::EncodeMessage(4, net::Message{sameState});
    CHECK(sameFrame && sameFrame->payload == frame->payload);

    auto bad = *frame;
    bad.payload[4] ^= 1;  // Snapshot version, after stateVersion.
    CheckDecodeError(bad, PayloadError::BadSnapshotVersion);
    bad = *frame;
    bad.payload[8] ^= 1;  // Snapshot checksum.
    CheckDecodeError(bad, PayloadError::BadSnapshotChecksum);
    bad = *frame;
    bad.payload[13] = 0xff;  // playerCount, after actorCount.
    CheckDecodeError(bad, PayloadError::InvalidField);
    bad = *frame;
    bad.payload.pop_back();
    CheckDecodeError(bad, PayloadError::Truncated);
}

void Test_Protocol_ResponsePayloads() {
    const net::Response rejected{0x04030201u, core::StepCode::StaleRequest, 6, std::nullopt};
    CheckWirePayload(rejected, {1, 2, 3, 4, 0, 10, 6, 0, 0, 0});

    core::Event event;
    event.type = core::EventType::Damage;
    event.source = 1;
    event.target = core::kEnemyActorBase;
    event.amount = std::numeric_limits<std::int16_t>::min();
    event.amountBase = std::numeric_limits<std::int16_t>::max();
    event.amountBonus = 2;
    event.amountAmp = -2;
    event.shieldAbsorbed = 4;
    event.hpLost = 5;
    event.status = core::StatusId::Regen;
    event.card = 31;
    event.phase = core::Phase::PlayerAction;
    event.index = 3;
    event.movedToDiscard = true;
    net::Response accepted{8, core::StepCode::Ok, 7, net::BattleUpdate{SnapshotFixture(), {event}}};
    auto frame = net::EncodeMessage(5, net::Message{accepted});
    CHECK(frame.has_value());
    if (!frame) {
        return;
    }
    auto result = net::DecodeMessage(*frame);
    const auto* reply = result.message ? std::get_if<net::Response>(&*result.message) : nullptr;
    CHECK(result.error == net::PayloadError::None);
    CHECK(reply && reply->requestId == 8 && reply->stateVersion == 7);
    CHECK(reply && reply->update && reply->update->events.size() == 1);
    if (reply && reply->update && reply->update->events.size() == 1) {
        const auto& decoded = reply->update->events.front();
        CHECK(decoded.amount == event.amount);
        CHECK(decoded.amountBase == event.amountBase);
        CHECK(decoded.amountAmp == event.amountAmp);
        CHECK(decoded.movedToDiscard);
        const auto reencoded = net::EncodeMessage(5, *result.message);
        CHECK(reencoded && reencoded->payload == frame->payload);
    }
    frame->payload.back() = 2;
    CheckDecodeError(*frame, PayloadError::InvalidField);
    frame->payload.back() = 1;
    frame->payload.push_back(0);
    CheckDecodeError(*frame, PayloadError::TrailingBytes);

    auto bad = net::EncodeMessage(5, net::Message{rejected});
    CHECK(bad.has_value());
    if (bad) {
        bad->payload[4] = 1;  // Success flag contradicts StaleRequest.
        CheckDecodeError(*bad, PayloadError::InvalidField);
    }
    accepted.update->events.resize(core::kMaxEventsPerStep + 1);
    CHECK(!net::EncodeMessage(5, net::Message{accepted}));
}
