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
    using Dealer = bool (*)(LanChapter&);
    LanError ListenChapter(std::uint16_t port, const core::BattleConfig& initial, std::uint32_t seed,
                           Dealer dealer, bool loopbackOnly = false);
    const ChapterState* Chapter() const {
        if (room_) return &room_->State();
        return view_ ? &*view_ : nullptr;
    }
    std::uint32_t Revision() const { return revision_; }
    LanError Choose(ChapterInput input);
    std::uint16_t LocalPort() const;
    LanError AcceptGuest(LanClock::time_point deadline);
    LanError Join(const char* address, std::uint16_t port);

    core::ActorId LocalActor() const { return actor_; }
    const core::World& World() const { return world_; }
    bool Pending() const { return pending_ != 0 || stagePending_; }

    BattleTick Submit(core::Command command);
    BattleTick Poll(LanClock::time_point deadline);

private:
    BattleTick Fail(LanError error);

    BattleTick AfterStep(BattleTick tick);
    LanError Publish();
    LanError ReceiveChapter(const ChapterSync& sync);

    std::optional<LanChapter> room_;
    std::optional<ChapterState> view_;
    Dealer dealer_ = nullptr;
    std::uint32_t revision_ = 0;
    std::uint32_t nextChapterSerial_ = 1;
    bool stagePending_ = false;
    LanPeer peer_;
    core::World world_;
    core::ActorId actor_ = core::kNoActor;
    std::optional<HostRequests> host_;
    std::optional<GuestRequests> guest_;
    std::uint32_t pending_ = 0;
};

}  // namespace net
