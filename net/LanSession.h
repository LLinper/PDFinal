#pragma once

#include <chrono>
#include <memory>

#include "ProtocolMessage.h"

namespace net {

using LanClock = std::chrono::steady_clock;
inline constexpr auto kHandshakeTimeout = std::chrono::seconds(5);

enum class LanError {
    None,
    SocketError,
    Timeout,
    Disconnected,
    VersionMismatch,
    BadFrame,
    BadPayload,
    BadSnapshot,
    UnexpectedMessage,
    Rejected,
};

// Blocking IPv4 transport. Run handshake and I/O off the rendering thread.
class LanPeer {
public:
    LanPeer();
    ~LanPeer();
    LanPeer(const LanPeer&) = delete;
    LanPeer& operator=(const LanPeer&) = delete;

    // Port zero lets Windows choose a free port, useful for local tests.
    LanError Listen(std::uint16_t port, bool loopbackOnly = false);
    std::uint16_t LocalPort() const;
    LanError Accept(LanClock::time_point deadline);
    LanError Connect(const char* address, std::uint16_t port, LanClock::time_point deadline);
    LanError Send(const Message& message, LanClock::time_point deadline);
    LanError Receive(Message& message, LanClock::time_point deadline);
    void Close();

private:
    struct Transport;
    std::unique_ptr<Transport> transport_;
};

// StartHost uses an already listening peer and an initial two-player world.
LanError StartHost(LanPeer& peer, const core::World& world);
LanError StartConnectedHost(LanPeer& peer, const core::World& world,
                            const ChapterState* chapter = nullptr);
LanError JoinHost(LanPeer& peer, const char* address, std::uint16_t port,
                  core::ActorId& actor, std::uint32_t& stateVersion, core::World& world,
                  std::optional<ChapterState>* chapter = nullptr);

// One tracker per live connection. Recreate it when a new battle starts.
class HostRequests {
public:
    explicit HostRequests(core::ActorId guestActor);

    // An empty result means the request sequence has a gap. Close the session.
    std::optional<Response> Handle(core::World& world, const Request& request);
    Response HandleLocal(core::World& world, core::Command command);
    std::uint32_t StateVersion() const { return stateVersion_; }

private:
    Response Step(core::World& world, std::uint32_t requestId, const core::Command& command);

    core::ActorId guestActor_;
    std::uint32_t stateVersion_ = 0;
    std::optional<Response> lastResponse_;
};

enum class ResponseAction { Applied, Rejected, Ignored, InvalidSnapshot };

class GuestRequests {
public:
    GuestRequests(core::ActorId actor, std::uint32_t stateVersion);

    // Call once when issuing a new command. Resends reuse the returned Request.
    std::optional<Request> MakeRequest(const core::World& world, core::Command command);
    // Play events only for Applied. A version already loaded is ignored.
    ResponseAction Apply(core::World& world, const Response& response);

private:
    core::ActorId actor_;
    std::uint32_t stateVersion_;
    std::uint32_t lastRequestId_ = 0;
};

}  // namespace net
