#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>

#include "LanSession.h"

#include <array>
#include <deque>
#include <limits>
#include <utility>

namespace net {
namespace {

LanError WaitForSocket(SOCKET socket, bool write, LanClock::time_point deadline) {
    const auto remaining = std::chrono::ceil<std::chrono::microseconds>(deadline - LanClock::now());
    if (remaining.count() <= 0) {
        return LanError::Timeout;
    }
    const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(remaining);
    timeval timeout{};
    timeout.tv_sec = static_cast<long>(seconds.count());
    timeout.tv_usec = static_cast<long>(
        std::chrono::duration_cast<std::chrono::microseconds>(remaining - seconds).count());

    fd_set ready;
    fd_set errors;
    FD_ZERO(&ready);
    FD_ZERO(&errors);
    FD_SET(socket, &ready);
    FD_SET(socket, &errors);
    const int count = select(0, write ? nullptr : &ready, write ? &ready : nullptr,
                             &errors, &timeout);
    if (count == 0) {
        return LanError::Timeout;
    }
    return count == SOCKET_ERROR || FD_ISSET(socket, &errors)
        ? LanError::SocketError : LanError::None;
}

bool MakeNonBlocking(SOCKET socket) {
    u_long enabled = 1;
    return ioctlsocket(socket, FIONBIO, &enabled) == 0;
}

LanError ToLanError(FrameError error) {
    return error == FrameError::BadVersion ? LanError::VersionMismatch : LanError::BadFrame;
}

template <typename T>
LanError ReceiveExpected(LanPeer& peer, T& message, LanClock::time_point deadline) {
    Message incoming;
    const auto error = peer.Receive(incoming, deadline);
    if (error != LanError::None) {
        return error;
    }
    auto* value = std::get_if<T>(&incoming);
    if (!value) {
        return LanError::UnexpectedMessage;
    }
    message = std::move(*value);
    return LanError::None;
}

LanError HostHandshake(LanPeer& peer, const core::Snapshot& snapshot, const ChapterState* chapter) {
    const auto deadline = LanClock::now() + kHandshakeTimeout;
    Hello hello;
    auto error = ReceiveExpected(peer, hello, deadline);
    if (error != LanError::None) {
        return error;
    }
    error = peer.Send(HelloAck{1, true}, deadline);
    if (error != LanError::None) {
        return error;
    }
    Ready ready;
    error = ReceiveExpected(peer, ready, deadline);
    if (error != LanError::None) {
        return error;
    }
    if (!ready.ready) return LanError::Rejected;
    if (chapter) return peer.Send(ChapterSync{0,*chapter,snapshot},deadline);
    return peer.Send(BattleStart{0, snapshot}, deadline);
}

LanError GuestHandshake(LanPeer& peer, LanClock::time_point deadline, HelloAck& ack,
                        BattleStart& start, std::optional<ChapterState>* chapter) {
    auto error = peer.Send(Hello{}, deadline);
    if (error != LanError::None) {
        return error;
    }
    error = ReceiveExpected(peer, ack, deadline);
    if (error != LanError::None) {
        return error;
    }
    if (!ack.accepted || ack.actor != 1) {
        return LanError::Rejected;
    }
    error = peer.Send(Ready{true}, deadline);
    if (error != LanError::None) return error;
    Message first;
    error = peer.Receive(first,deadline);
    if (error != LanError::None) return error;
    if (auto* single = std::get_if<BattleStart>(&first)) {
        if (chapter) chapter->reset();
        start = *single;
        return LanError::None;
    }
    const auto* opening = std::get_if<ChapterSync>(&first);
    if (!chapter || !opening || opening->revision || opening->state.node || !opening->battle)
        return LanError::UnexpectedMessage;
    *chapter = opening->state;
    start = {0,*opening->battle};
    return LanError::None;
}

}  // namespace

struct LanPeer::Transport {
    Transport() {
        WSADATA data{};
        started = WSAStartup(MAKEWORD(2, 2), &data) == 0;
    }

    ~Transport() {
        Reset();
        if (started) {
            WSACleanup();
        }
    }

    void Reset() {
        if (socket != INVALID_SOCKET) {
            closesocket(socket);
            socket = INVALID_SOCKET;
        }
        listening = false;
        sequence = 0;
        decoder = FrameDecoder{};
        frames.clear();
    }

    bool Open() {
        Reset();
        if (!started) {
            return false;
        }
        socket = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (socket == INVALID_SOCKET || !MakeNonBlocking(socket)) {
            Reset();
            return false;
        }
        return true;
    }

    bool started = false;
    bool listening = false;
    SOCKET socket = INVALID_SOCKET;
    std::uint32_t sequence = 0;
    FrameDecoder decoder;
    std::deque<Frame> frames;
};

LanPeer::LanPeer() : transport_(std::make_unique<Transport>()) {}
LanPeer::~LanPeer() = default;

LanError LanPeer::Listen(std::uint16_t port, bool loopbackOnly) {
    if (!transport_->Open()) {
        return LanError::SocketError;
    }
    sockaddr_in local{};
    local.sin_family = AF_INET;
    local.sin_port = htons(port);
    local.sin_addr.s_addr = htonl(loopbackOnly ? INADDR_LOOPBACK : INADDR_ANY);
    const BOOL exclusive = TRUE;
    const auto socket = transport_->socket;
    if (setsockopt(socket, SOL_SOCKET, SO_EXCLUSIVEADDRUSE,
                   reinterpret_cast<const char*>(&exclusive), sizeof(exclusive)) == SOCKET_ERROR
        || bind(socket, reinterpret_cast<const sockaddr*>(&local), sizeof(local)) == SOCKET_ERROR
        || listen(socket, 1) == SOCKET_ERROR) {
        Close();
        return LanError::SocketError;
    }
    transport_->listening = true;
    return LanError::None;
}

std::uint16_t LanPeer::LocalPort() const {
    sockaddr_in local{};
    int length = sizeof(local);
    if (getsockname(transport_->socket, reinterpret_cast<sockaddr*>(&local), &length)
        == SOCKET_ERROR) {
        return 0;
    }
    return ntohs(local.sin_port);
}

LanError LanPeer::Accept(LanClock::time_point deadline) {
    if (!transport_->listening) {
        return LanError::SocketError;
    }
    const auto error = WaitForSocket(transport_->socket, false, deadline);
    if (error != LanError::None) {
        return error;
    }
    const auto accepted = accept(transport_->socket, nullptr, nullptr);
    if (accepted == INVALID_SOCKET) {
        return LanError::SocketError;
    }
    Close();
    if (!MakeNonBlocking(accepted)) {
        closesocket(accepted);
        return LanError::SocketError;
    }
    transport_->socket = accepted;
    return LanError::None;
}

LanError LanPeer::Connect(const char* address, std::uint16_t port, LanClock::time_point deadline) {
    sockaddr_in remote{};
    remote.sin_family = AF_INET;
    remote.sin_port = htons(port);
    if (InetPtonA(AF_INET, address, &remote.sin_addr) != 1 || !transport_->Open()) {
        return LanError::SocketError;
    }
    const auto socket = transport_->socket;
    if (connect(socket, reinterpret_cast<const sockaddr*>(&remote), sizeof(remote)) == 0) {
        return LanError::None;
    }
    auto error = LanError::SocketError;
    if (WSAGetLastError() == WSAEWOULDBLOCK) {
        error = WaitForSocket(socket, true, deadline);
    }
    if (error != LanError::None) {
        Close();
    }
    return error;
}

LanError LanPeer::Send(const Message& message, LanClock::time_point deadline) {
    if (transport_->socket == INVALID_SOCKET || transport_->listening) {
        return LanError::Disconnected;
    }
    const auto frame = EncodeMessage(transport_->sequence + 1, message);
    const auto bytes = frame ? EncodeFrame(*frame) : std::nullopt;
    if (!bytes) {
        return LanError::BadPayload;
    }
    std::size_t offset = 0;
    while (offset < bytes->size()) {
        const auto error = WaitForSocket(transport_->socket, true, deadline);
        if (error != LanError::None) {
            Close();
            return error;
        }
        const int sent = send(transport_->socket,
            reinterpret_cast<const char*>(bytes->data() + offset),
            static_cast<int>(bytes->size() - offset), 0);
        if (sent == SOCKET_ERROR && WSAGetLastError() == WSAEWOULDBLOCK) {
            continue;
        }
        if (sent <= 0) {
            Close();
            return LanError::Disconnected;
        }
        offset += static_cast<std::size_t>(sent);
    }
    ++transport_->sequence;
    return LanError::None;
}

LanError LanPeer::Receive(Message& message, LanClock::time_point deadline) {
    if (transport_->socket == INVALID_SOCKET || transport_->listening) {
        return LanError::Disconnected;
    }
    while (transport_->frames.empty()) {
        const auto error = WaitForSocket(transport_->socket, false, deadline);
        if (error != LanError::None) {
            return error;
        }
        std::array<std::uint8_t, 4096> bytes{};
        const int size = recv(transport_->socket, reinterpret_cast<char*>(bytes.data()),
                              static_cast<int>(bytes.size()), 0);
        if (size == SOCKET_ERROR && WSAGetLastError() == WSAEWOULDBLOCK) {
            continue;
        }
        if (size <= 0) {
            const auto frameError = transport_->decoder.EndOfInput();
            Close();
            return frameError == FrameError::None ? LanError::Disconnected : ToLanError(frameError);
        }
        std::vector<Frame> frames;
        const auto frameError = transport_->decoder.Feed(bytes.data(), size, frames);
        if (frameError != FrameError::None) {
            Close();
            return ToLanError(frameError);
        }
        for (auto& frame : frames) {
            transport_->frames.push_back(std::move(frame));
        }
    }
    auto decoded = DecodeMessage(transport_->frames.front());
    transport_->frames.pop_front();
    if (!decoded.message) {
        Close();
        if (decoded.error == PayloadError::BadSnapshotChecksum) {
            return LanError::BadSnapshot;
        }
        return decoded.error == PayloadError::BadSnapshotVersion
            ? LanError::VersionMismatch : LanError::BadPayload;
    }
    message = std::move(*decoded.message);
    return LanError::None;
}

void LanPeer::Close() {
    transport_->Reset();
}

LanError StartHost(LanPeer& peer, const core::World& world) {
    if (!world.IsValid() || world.State().playerCount != 2) {
        return LanError::BadSnapshot;
    }
    const auto accepted = peer.Accept(LanClock::now() + kHandshakeTimeout);
    const auto error = accepted == LanError::None ? StartConnectedHost(peer, world) : accepted;
    if (error != LanError::None) {
        peer.Close();
    }
    return error;
}

LanError StartConnectedHost(LanPeer& peer, const core::World& world, const ChapterState* chapter) {
    const auto error = world.IsValid() && world.State().playerCount == 2
        ? HostHandshake(peer, world.Save(),chapter) : LanError::BadSnapshot;
    if (error != LanError::None) {
        peer.Close();
    }
    return error;
}

LanError JoinHost(LanPeer& peer, const char* address, std::uint16_t port,
                  core::ActorId& actor, std::uint32_t& stateVersion, core::World& world,
                  std::optional<ChapterState>* chapter) {
    const auto deadline = LanClock::now() + kHandshakeTimeout;
    auto error = peer.Connect(address, port, deadline);
    HelloAck ack;
    BattleStart start;
    if (error == LanError::None) {
        error = GuestHandshake(peer, deadline, ack, start, chapter);
    }
    if (error == LanError::None &&
        (start.snapshot.state.playerCount != 2 || !world.Load(start.snapshot))) {
        error = LanError::BadSnapshot;
    }
    if (error != LanError::None) {
        peer.Close();
        return error;
    }
    actor = ack.actor;
    stateVersion = start.stateVersion;
    return LanError::None;
}

HostRequests::HostRequests(core::ActorId guestActor) : guestActor_(guestActor) {}

std::optional<Response> HostRequests::Handle(core::World& world, const Request& request) {
    const std::uint32_t lastId = lastResponse_ ? lastResponse_->requestId : 0;
    if (request.requestId == 0 || request.command.round == 0 ||
        (request.requestId > lastId && request.requestId - lastId > 1)) {
        return std::nullopt;
    }
    if (request.requestId == lastId) {
        return lastResponse_;
    }
    if (request.requestId < lastId) {
        return Response{request.requestId, core::StepCode::StaleRequest, stateVersion_, std::nullopt};
    }
    auto command = request.command;
    command.actor = guestActor_;
    lastResponse_ = Step(world, request.requestId, command);
    return lastResponse_;
}

Response HostRequests::HandleLocal(core::World& world, core::Command command) {
    command.actor = 0;
    return Step(world, kHostUpdateId, command);
}

Response HostRequests::Step(core::World& world, std::uint32_t requestId, const core::Command& command) {
    auto result = world.Step(command);
    Response response{requestId, result.code, stateVersion_, std::nullopt};
    if (result.code == core::StepCode::Ok) {
        response.stateVersion = ++stateVersion_;
        response.update = BattleUpdate{
            world.Save(), std::vector<core::Event>(result.events, result.events + result.eventCount)};
    }
    return response;
}

GuestRequests::GuestRequests(core::ActorId actor, std::uint32_t stateVersion)
    : actor_(actor), stateVersion_(stateVersion) {}

std::optional<Request> GuestRequests::MakeRequest(const core::World& world, core::Command command) {
    if (!world.IsValid() || world.State().round == 0 ||
        lastRequestId_ == (std::numeric_limits<std::uint32_t>::max)()) {
        return std::nullopt;
    }
    command.actor = actor_;
    command.round = world.State().round;
    return Request{++lastRequestId_, command};
}

ResponseAction GuestRequests::Apply(core::World& world, const Response& response) {
    if (response.requestId > lastRequestId_ ||
        response.stateVersion < stateVersion_ || response.code == core::StepCode::StaleRequest ||
        (response.code == core::StepCode::Ok && response.stateVersion == stateVersion_)) {
        return ResponseAction::Ignored;
    }
    if (response.code != core::StepCode::Ok) {
        return ResponseAction::Rejected;
    }
    if (!response.update || !world.Load(response.update->snapshot)) {
        return ResponseAction::InvalidSnapshot;
    }
    stateVersion_ = response.stateVersion;
    return ResponseAction::Applied;
}

}  // namespace net
