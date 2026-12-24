#include "ProtocolMessage.h"

#include <cstdint>
#include <limits>
#include <type_traits>
#include <utility>

namespace net {
namespace {

using Bytes = std::vector<std::uint8_t>;

class PayloadStatus {
public:
    bool Ok() const { return error_ == PayloadError::None; }
    PayloadError Error() const { return error_; }

    void Require(bool condition, PayloadError error = PayloadError::InvalidField) {
        if (!condition && Ok()) {
            error_ = error;
        }
    }

private:
    PayloadError error_ = PayloadError::None;
};

class Writer : public PayloadStatus {
public:
    explicit Writer(Bytes& bytes) : bytes_(bytes) {}

    template <typename T>
    void Field(T value) {
        static_assert(sizeof(T) <= sizeof(std::uint32_t));
        using U = std::make_unsigned_t<T>;
        const auto bits = static_cast<std::uint32_t>(static_cast<U>(value));
        for (std::size_t i = 0; i < sizeof(T); ++i) {
            bytes_.push_back(static_cast<std::uint8_t>(bits >> (8 * i)));
        }
    }

    void Field(bool value) { Field(static_cast<std::uint8_t>(value)); }

private:
    Bytes& bytes_;
};

class Reader : public PayloadStatus {
public:
    explicit Reader(const Bytes& bytes) : bytes_(bytes) {}

    template <typename T>
    void Field(T& value) {
        static_assert(sizeof(T) <= sizeof(std::uint32_t));
        if (!Ok()) {
            return;
        }
        Require(bytes_.size() - position_ >= sizeof(T), PayloadError::Truncated);
        if (!Ok()) {
            return;
        }

        std::uint32_t bits = 0;
        for (std::size_t i = 0; i < sizeof(T); ++i) {
            bits |= static_cast<std::uint32_t>(bytes_[position_++]) << (8 * i);
        }
        if constexpr (std::is_same_v<T, std::int16_t>) {
            // Interpret a signed wire value without narrowing a large unsigned value.
            const auto signedValue = static_cast<std::int32_t>(bits);
            value = static_cast<T>(signedValue > std::numeric_limits<T>::max()
                                       ? signedValue - 65536 : signedValue);
        } else {
            value = static_cast<T>(bits);
        }
    }

    void Field(bool& value) {
        std::uint8_t raw = 0;
        Field(raw);
        Require(raw <= 1);
        value = raw == 1;
    }

    bool AtEnd() const { return position_ == bytes_.size(); }

private:
    const Bytes& bytes_;
    std::size_t position_ = 0;
};

template <typename IO, typename... Fields>
void FieldsInOrder(IO& io, Fields&... values) {
    (io.Field(values), ...);
}

template <typename IO, typename E>
void EnumField(IO& io, E& value, std::remove_const_t<E> largest) {
    using U = std::underlying_type_t<std::remove_const_t<E>>;
    U raw = static_cast<U>(value);
    io.Field(raw);
    io.Require(raw <= static_cast<U>(largest));
    if constexpr (std::is_same_v<IO, Reader>) {
        value = static_cast<E>(raw);
    }
}

template <typename IO, typename Count, typename T, std::size_t N>
void CountedFields(IO& io, Count& count, T (&values)[N]) {
    io.Field(count);
    io.Require(count <= N);
    if (io.Ok()) {
        for (std::size_t i = 0; i < count; ++i) {
            io.Field(values[i]);
        }
    }
}

template <typename IO, typename Actor>
void ActorFields(IO& io, Actor& actor) {
    EnumField(io, actor.kind, core::ActorKind::Enemy);
    FieldsInOrder(io, actor.characterId, actor.enemyId, actor.enemyScriptIndex,
                  actor.enemyPhaseTwo, actor.hp, actor.maxHp, actor.shield,
                  actor.atkPhys, actor.atkMagic, actor.energy);
    for (auto& status : actor.status) {
        EnumField(io, status.id, core::StatusId::Regen);
        io.Field(status.layers);
    }
    CountedFields(io, actor.handCount, actor.hand);
    CountedFields(io, actor.drawCount, actor.draw);
    CountedFields(io, actor.discardCount, actor.discard);
    CountedFields(io, actor.relicCount, actor.relics);
    FieldsInOrder(io, actor.intent, actor.intentTarget, actor.hasEndedTurn);
}

template <typename IO, typename Snapshot>
void SnapshotFields(IO& io, Snapshot& snapshot) {
    FieldsInOrder(io, snapshot.version, snapshot.checksum);
    io.Require(snapshot.version == core::kSnapshotVersion, PayloadError::BadSnapshotVersion);
    auto& state = snapshot.state;
    FieldsInOrder(io, state.actorCount, state.playerCount, state.enemyCount);
    EnumField(io, state.phase, core::Phase::BattleOver);
    io.Field(state.battleStartApplied);
    EnumField(io, state.outcome, core::Outcome::Defeat);
    FieldsInOrder(io, state.round, state.rngState);
    io.Require(state.playerCount >= 1 && state.playerCount <= 2 &&
               state.enemyCount >= 1 && state.enemyCount <= core::kMaxEnemies &&
               state.actorCount == state.playerCount + state.enemyCount);
    if (!io.Ok()) {
        return;
    }

    // Actor IDs are sparse. Only active slots and used array entries are on the wire.
    for (std::size_t i = 0; i < state.playerCount; ++i) {
        ActorFields(io, state.actors[core::kPlayerActorBase + i]);
    }
    for (std::size_t i = 0; i < state.enemyCount; ++i) {
        ActorFields(io, state.actors[core::kEnemyActorBase + i]);
    }
    if (io.Ok()) {
        io.Require(snapshot.checksum == core::SnapshotChecksum(state),
                   PayloadError::BadSnapshotChecksum);
    }
}

template <typename IO, typename Event>
void EventFields(IO& io, Event& event) {
    EnumField(io, event.type, core::EventType::ActorDowned);
    FieldsInOrder(io, event.source, event.target, event.amount, event.amountBase,
                  event.amountBonus, event.amountAmp, event.shieldAbsorbed, event.hpLost);
    EnumField(io, event.status, core::StatusId::Regen);
    io.Field(event.card);
    EnumField(io, event.phase, core::Phase::BattleOver);
    FieldsInOrder(io, event.index, event.movedToDiscard);
}

template <typename IO, typename Data>
void ChapterFields(IO& io, Data& data) {
    auto& state = data.state;
    FieldsInOrder(io, data.revision, state.node, state.rounds);
    EnumField(io, state.stage, Stage::Final);
    EnumField(io, state.outcome, core::Outcome::Defeat);
    const bool battle = state.stage == Stage::Battle;
    const bool final = state.stage == Stage::Final;
    io.Require(state.node <= 6 && state.stage != Stage::Deal &&
               (final == (state.outcome != core::Outcome::Ongoing)) &&
               (state.outcome != core::Outcome::Victory || state.node == 6) &&
               (state.node != 6 || battle || final) &&
               (state.node != 5 || state.stage == Stage::Ready) &&
               (state.node != 2 || state.stage == Stage::Reward || state.stage == Stage::Ready));
    for (auto& member : state.members) {
        auto& p = member.setup;
        FieldsInOrder(io, p.characterId, p.hp, member.ready);
        EnumField(io,member.pick,Pick::Skipped);
        io.Require(p.characterId < core::kCharacterCount && p.hp >= 0 &&
                   p.hp <= core::kCharacters[p.characterId].maxHp &&
                   (!member.ready || state.stage == Stage::Ready) &&
                   (state.stage != Stage::Ready || p.hp > 0));
    }
    io.Require(!(state.members[0].ready && state.members[1].ready));
    auto& guest = state.members[1];
    auto& offer = guest.offer;
    if (state.stage == Stage::Reward && guest.pick == Pick::Pending) {
        const bool chest = state.node == 2;
        if constexpr (std::is_same_v<IO, Reader>) {
            offer.pending = true;
            offer.kind = chest ? core::RewardKind::Relic : core::RewardKind::Card;
        }
        io.Require(offer.pending && offer.kind == (chest ? core::RewardKind::Relic : core::RewardKind::Card));
        io.Field(offer.count);
        io.Require(offer.count == core::kMaxRewardChoices);
        if (!io.Ok()) return;
        for (int i=0; i<offer.count; ++i) {
            auto& id = chest ? offer.relics[i] : offer.cards[i];
            io.Field(id);
            io.Require(id < (chest ? core::kRelicCount : core::kCardCount));
            for (int j=0; j<i; ++j) io.Require(id != (chest ? offer.relics[j] : offer.cards[j]));
        }
    }
    if constexpr (std::is_same_v<IO, Reader>) {
        if (battle) data.battle.emplace();
    }
    io.Require(data.battle.has_value() == battle);
    if (battle && io.Ok()) {
        SnapshotFields(io,*data.battle);
        const auto& opening = data.battle->state;
        const auto group = ChapterEncounter(state.node);
        io.Require(opening.playerCount == 2 && opening.outcome == core::Outcome::Ongoing &&
                   group && opening.enemyCount == group->enemyCount);
        if (!io.Ok()) return;
        for (int i=0; i<opening.enemyCount; ++i)
            io.Require(opening.actors[core::kEnemyActorBase+i].enemyId == group->enemyIds[i]);
        for (int i=0; i<2; ++i)
            io.Require(opening.actors[i].characterId == state.members[i].setup.characterId &&
                       opening.actors[i].hp == state.members[i].setup.hp);
    }
}

template <typename IO, typename Data>
void MessageFields(IO& io, Data& data) {
    using T = std::remove_const_t<Data>;
    if constexpr (std::is_same_v<T, ChapterRequest>) {
        auto& input = data.input;
        io.Field(input.node);
        EnumField(io,input.action,ChapterAction::Ready);
        io.Field(input.index);
        io.Field(data.serial);
        io.Require(data.serial != 0);
        io.Require(input.node < 6 && (input.action == ChapterAction::Choose ?
                   input.index < core::kMaxRewardChoices : input.index == 0));
    } else if constexpr (std::is_same_v<T, ChapterSync>) {
        ChapterFields(io,data);
    } else if constexpr (std::is_same_v<T, HelloAck>) {
        FieldsInOrder(io, data.actor, data.accepted);
        io.Require(data.actor < core::kMaxPlayers ||
                   (!data.accepted && data.actor == core::kNoActor));
    } else if constexpr (std::is_same_v<T, Ready>) {
        io.Field(data.ready);
    } else if constexpr (std::is_same_v<T, BattleStart>) {
        io.Field(data.stateVersion);
        SnapshotFields(io, data.snapshot);
    } else if constexpr (std::is_same_v<T, Request>) {
        io.Field(data.requestId);
        auto& cmd = data.command;
        EnumField(io, cmd.verb, core::Verb::EndTurn);
        FieldsInOrder(io, cmd.actor, cmd.handIndex, cmd.target, cmd.round);
        // Zero bypasses the core's stale-round check and is reserved for offline use.
        io.Require(data.requestId != 0 && cmd.round != 0);
    } else if constexpr (std::is_same_v<T, Response>) {
        bool success = data.update.has_value();
        FieldsInOrder(io, data.requestId, success);
        EnumField(io, data.code, core::StepCode::InternalError);
        io.Field(data.stateVersion);
        io.Require(success == (data.code == core::StepCode::Ok) &&
                   (data.requestId != kHostUpdateId || success));
        if (!io.Ok() || !success) {
            return;
        }

        if constexpr (std::is_same_v<IO, Reader>) {
            data.update.emplace();
        }
        auto& update = *data.update;
        SnapshotFields(io, update.snapshot);
        io.Require(update.events.size() <= core::kMaxEventsPerStep);
        std::uint16_t count = static_cast<std::uint16_t>(update.events.size());
        io.Field(count);
        io.Require(count <= core::kMaxEventsPerStep);
        if (!io.Ok()) {
            return;
        }
        if constexpr (std::is_same_v<IO, Reader>) {
            update.events.resize(count);
        }
        for (auto& event : update.events) {
            EventFields(io, event);
        }
    } else {
        static_assert(std::is_same_v<T, Hello>, "Unhandled message type");
    }
}

template <typename T>
DecodedMessage ReadPayload(const Bytes& bytes) {
    T value{};
    Reader io(bytes);
    MessageFields(io, value);
    io.Require(io.AtEnd(), PayloadError::TrailingBytes);
    if (!io.Ok()) {
        return {io.Error(), std::nullopt};
    }
    return {PayloadError::None, Message{std::move(value)}};
}

}  // namespace

std::optional<Frame> EncodeMessage(std::uint32_t sequence, const Message& message) {
    Frame frame;
    frame.sequence = sequence;
    Writer io(frame.payload);
    std::visit([&](const auto& data) {
        frame.type = std::decay_t<decltype(data)>::type;
        MessageFields(io, data);
    }, message);
    if (!io.Ok() || frame.payload.size() > kMaxFramePayload) {
        return std::nullopt;
    }
    return frame;
}

DecodedMessage DecodeMessage(const Frame& frame) {
    if (frame.payload.size() > kMaxFramePayload) {
        return {PayloadError::InvalidField, std::nullopt};
    }
    switch (frame.type) {
        case MessageType::ChapterSync: return ReadPayload<ChapterSync>(frame.payload);
        case MessageType::ChapterRequest: return ReadPayload<ChapterRequest>(frame.payload);
        case MessageType::Hello:       return ReadPayload<Hello>(frame.payload);
        case MessageType::HelloAck:    return ReadPayload<HelloAck>(frame.payload);
        case MessageType::Ready:       return ReadPayload<Ready>(frame.payload);
        case MessageType::BattleStart: return ReadPayload<BattleStart>(frame.payload);
        case MessageType::Request:     return ReadPayload<Request>(frame.payload);
        case MessageType::Response:    return ReadPayload<Response>(frame.payload);
    }
    return {PayloadError::BadType, std::nullopt};
}

}  // namespace net
