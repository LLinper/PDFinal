#pragma once

#include "LanSession.h"

namespace net {

struct BattleTick {
    LanError error = LanError::None;
    std::optional<core::StepCode> code;
    std::optional<std::vector<core::Event>> appliedEvents;
};

// Used by one thread at a time. Transfer ownership to the UI after joining.
class BattleSession {
public:
    LanError Listen(std::uint16_t port, const core::BattleConfig& config, std::uint32_t seed,
                    bool loopbackOnly = false);
    std::uint16_t LocalPort() const;
    LanError AcceptGuest(LanClock::time_point deadline);
    LanError Join(const char* address, std::uint16_t port);

    core::ActorId LocalActor() const { return actor_; }
    const core::World& World() const { return world_; }
    bool Pending() const { return pending_ != 0; }

    BattleTick Submit(core::Command command);
    BattleTick Poll(LanClock::time_point deadline);

private:
    BattleTick Fail(LanError error);

    LanPeer peer_;
    core::World world_;
    core::ActorId actor_ = core::kNoActor;
    std::optional<HostRequests> host_;
    std::optional<GuestRequests> guest_;
    std::uint32_t pending_ = 0;
};

}  // namespace net
