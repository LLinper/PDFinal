#include "BattleSession.h"

#include <utility>

namespace net {
namespace {

constexpr auto kSendTimeout = std::chrono::milliseconds(150);

BattleTick Applied(Response& response) {
    BattleTick tick;
    tick.code = response.code;
    if (response.update) {
        tick.appliedEvents = std::move(response.update->events);
    }
    return tick;
}

}  // namespace

LanError BattleSession::Listen(std::uint16_t port, const core::BattleConfig& config,
                               std::uint32_t seed, bool loopbackOnly) {
    world_ = core::World::Create(config, seed);
    if (!world_.IsValid() || world_.State().playerCount != 2) {
        return LanError::BadSnapshot;
    }
    return peer_.Listen(port, loopbackOnly);
}

LanError BattleSession::ListenChapter(std::uint16_t port, const core::BattleConfig& initial,
                                      std::uint32_t seed, Dealer dealer, bool loopbackOnly) {
    revision_ = 0;
    room_ = LanChapter::Start(initial,seed);
    if (!room_ || !dealer) return LanError::BadPayload;
    dealer_ = dealer;
    const auto config = room_->Battle();
    if (!config) return LanError::BadSnapshot;
    return Listen(port,*config,seed,loopbackOnly);
}

std::uint16_t BattleSession::LocalPort() const {
    return peer_.LocalPort();
}

LanError BattleSession::AcceptGuest(LanClock::time_point deadline) {
    auto error = peer_.Accept(deadline);
    if (error == LanError::None) {
        error = StartConnectedHost(peer_, world_, Chapter());
        if (error == LanError::Timeout) {
            // A connected peer that stopped answering is different from an empty room.
            return LanError::Disconnected;
        }
    }
    if (error == LanError::None) {
        actor_ = 0;
        host_.emplace(core::ActorId{1});
    }
    return error;
}

LanError BattleSession::Join(const char* address, std::uint16_t port) {
    std::uint32_t version = 0;
    const auto error = JoinHost(peer_, address, port, actor_, version, world_, &view_);
    if (error == LanError::None) {
        guest_.emplace(actor_, version);
        nextChapterSerial_ = 1;
    }
    return error;
}

BattleTick BattleSession::Fail(LanError error) {
    peer_.Close();
    room_.reset();
    revision_ = 0;
    view_.reset();
    stagePending_ = false;
    host_.reset();
    guest_.reset();
    actor_ = core::kNoActor;
    pending_ = 0;
    return {error, std::nullopt, std::nullopt};
}

// The terminal battle response is sent first. Both renderers can finish playing
// their local event queue before consuming the next stage, even at different FPS.
BattleTick BattleSession::AfterStep(BattleTick tick) {
    if (room_ && tick.appliedEvents && world_.State().outcome != core::Outcome::Ongoing) {
        if (!room_->Complete(world_.State())) return Fail(LanError::BadSnapshot);
        tick.error = Publish();
    }
    return tick;
}

LanError BattleSession::Publish() {
    if (room_->State().stage == Stage::Deal && (!dealer_(*room_) || room_->State().stage == Stage::Deal))
        return Fail(LanError::BadPayload).error;
    ChapterSync sync{++revision_,room_->State(),std::nullopt};
    if (sync.state.stage == Stage::Battle) {
        const auto config = room_->Battle();
        if (!config) return Fail(LanError::BadSnapshot).error;
        world_ = core::World::Create(*config,sync.state.rngState);
        if (!world_.IsValid()) return Fail(LanError::BadSnapshot).error;
        sync.battle = world_.Save();
        host_.emplace(core::ActorId{1});
    }
    const auto error = peer_.Send(sync,LanClock::now()+kSendTimeout);
    return error == LanError::None ? error : Fail(error).error;
}

LanError BattleSession::Choose(ChapterInput input) {
    const auto* state = Chapter();
    if (!state || Pending() || input.node != state->node || actor_ >= 2) return LanError::Rejected;
    const auto& me = state->members[actor_];
    if (input.action == ChapterAction::Ready) {
        if (state->stage != Stage::Ready || me.ready || input.index) return LanError::Rejected;
    } else if (state->stage != Stage::Reward || !me.offer.pending ||
               (input.action == ChapterAction::Choose ? input.index >= me.offer.count :
                input.action != ChapterAction::Skip || input.index != 0)) return LanError::Rejected;
    if (room_) return room_->Apply(0,input) ? Publish() : LanError::Rejected;
    const auto error = peer_.Send(ChapterRequest{input,nextChapterSerial_},LanClock::now()+kSendTimeout);
    if (error != LanError::None) return Fail(error).error;
    ++nextChapterSerial_;
    stagePending_ = true;
    return LanError::None;
}

LanError BattleSession::ReceiveChapter(const ChapterSync& sync) {
    if (!view_ || !guest_ || sync.revision != revision_+1) return LanError::UnexpectedMessage;
    const auto& next = sync.state;
    const auto stage = view_->stage;
    const bool advance = next.node == view_->node+1;
    if (advance) {
        if (stage != Stage::Ready || (!view_->members[1].ready && !stagePending_) ||
            (next.node == 2 ? next.stage != Stage::Reward :
             next.node == 5 ? next.stage != Stage::Ready : next.stage != Stage::Battle))
            return LanError::UnexpectedMessage;
    } else if (next.node != view_->node || stage == Stage::Final || next.stage == Stage::Battle ||
               (stage == Stage::Ready && next.stage != Stage::Ready) ||
               (stage == Stage::Reward && next.stage != Stage::Reward && next.stage != Stage::Ready) ||
               (stage == Stage::Battle && (world_.State().outcome == core::Outcome::Ongoing ||
                (next.stage == Stage::Final ? next.outcome != world_.State().outcome :
                 world_.State().outcome != core::Outcome::Victory || next.node == 6)))) {
        return LanError::UnexpectedMessage;
    }
    if (sync.battle) {
        if (!world_.Load(*sync.battle)) return LanError::BadSnapshot;
        guest_.emplace(actor_,0);
    }
    // A host-only update can cross a guest click in flight. Keep the button locked
    // until this guest's own pick/ready bit changes or the room advances.
    if (advance || next.stage != stage || next.members[1].ready ||
        (stage == Stage::Reward && !next.members[1].offer.pending)) stagePending_ = false;
    pending_ = 0;
    revision_ = sync.revision;
    view_ = next;
    return LanError::None;
}

BattleTick BattleSession::Submit(core::Command command) {
    if (Chapter() && (Chapter()->stage != Stage::Battle ||
                      world_.State().outcome != core::Outcome::Ongoing)) return {};
    if (command.round == 0) {
        command.round = world_.State().round;
    }
    const auto deadline = LanClock::now() + kSendTimeout;
    if (host_) {
        auto response = host_->HandleLocal(world_, command);
        if (response.update) {
            const auto error = peer_.Send(response, deadline);
            if (error != LanError::None) {
                return Fail(error);
            }
        }
        return AfterStep(Applied(response));
    }
    if (!guest_ || Pending()) {
        return {};
    }
    const auto request = guest_->MakeRequest(world_, command);
    if (!request) {
        return Fail(LanError::BadPayload);
    }
    const auto error = peer_.Send(*request, deadline);
    if (error != LanError::None) {
        return Fail(error);
    }
    pending_ = request->requestId;
    return {};
}

BattleTick BattleSession::Poll(LanClock::time_point deadline) {
    Message incoming;
    const auto error = peer_.Receive(incoming, deadline);
    if (error == LanError::Timeout) {
        return {};
    }
    if (error != LanError::None) {
        return Fail(error);
    }
    if (const auto* sync = std::get_if<ChapterSync>(&incoming)) {
        const auto status = ReceiveChapter(*sync);
        return status == LanError::None ? BattleTick{} : Fail(status);
    }
    // A delayed Ready can arrive after the next battle has already started.
    if (room_) {
        if (const auto* choice = std::get_if<ChapterRequest>(&incoming)) {
            if (!room_->ApplyGuest(choice->input,choice->serial)) return {};
            return {Publish(),std::nullopt,std::nullopt};
        }
        if (room_->State().stage != Stage::Battle) {
            // A guest command may cross the host's last hit.
            if (std::holds_alternative<Request>(incoming)) return {};
            return Fail(LanError::UnexpectedMessage);
        }
    }
    if (view_ && view_->stage != Stage::Battle) return Fail(LanError::UnexpectedMessage);
    if (host_) {
        const auto* request = std::get_if<Request>(&incoming);
        const auto previous = host_->StateVersion();
        auto response = request ? host_->Handle(world_, *request) : std::nullopt;
        if (!response) {
            return Fail(LanError::UnexpectedMessage);
        }
        const auto sent = peer_.Send(*response, LanClock::now() + kSendTimeout);
        if (sent != LanError::None) {
            return Fail(sent);
        }
        // Replayed responses are sent back but only new state changes animate locally.
        return host_->StateVersion() != previous ? AfterStep(Applied(*response)) : BattleTick{};
    }
    auto* response = std::get_if<Response>(&incoming);
    if (!guest_ || !response) {
        return Fail(LanError::UnexpectedMessage);
    }
    const auto outcome = guest_->Apply(world_, *response);
    const bool acknowledged = Pending() && response->requestId == pending_;
    if (acknowledged) {
        pending_ = 0;
    }
    switch (outcome) {
    case ResponseAction::Applied: return Applied(*response);
    case ResponseAction::InvalidSnapshot: return Fail(LanError::BadSnapshot);
    case ResponseAction::Rejected:
        return {LanError::None, response->code, std::nullopt};
    case ResponseAction::Ignored:
        return acknowledged ? BattleTick{LanError::None, response->code, std::nullopt}
                            : BattleTick{};
    }
    return {};
}

}  // namespace net
