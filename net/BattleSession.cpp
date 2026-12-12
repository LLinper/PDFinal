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

std::uint16_t BattleSession::LocalPort() const {
    return peer_.LocalPort();
}

LanError BattleSession::AcceptGuest(LanClock::time_point deadline) {
    auto error = peer_.Accept(deadline);
    if (error == LanError::None) {
        error = StartConnectedHost(peer_, world_);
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
    const auto error = JoinHost(peer_, address, port, actor_, version, world_);
    if (error == LanError::None) {
        guest_.emplace(actor_, version);
    }
    return error;
}

BattleTick BattleSession::Fail(LanError error) {
    peer_.Close();
    host_.reset();
    guest_.reset();
    actor_ = core::kNoActor;
    pending_ = 0;
    return {error, std::nullopt, std::nullopt};
}

BattleTick BattleSession::Submit(core::Command command) {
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
        return Applied(response);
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
        return host_->StateVersion() != previous ? Applied(*response) : BattleTick{};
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
