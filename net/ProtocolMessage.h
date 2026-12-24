#pragma once

#include <optional>
#include <variant>
#include <vector>

#include "ProtocolFrame.h"
#include "LanChapter.h"
#include "core/Core.h"

namespace net {

struct Hello {
    static constexpr MessageType type = MessageType::Hello;
};

struct HelloAck {
    static constexpr MessageType type = MessageType::HelloAck;
    core::ActorId actor = core::kNoActor;
    bool accepted = false;
};

struct Ready {
    static constexpr MessageType type = MessageType::Ready;
    bool ready = false;
};

struct BattleStart {
    static constexpr MessageType type = MessageType::BattleStart;
    std::uint32_t stateVersion = 0;
    core::Snapshot snapshot;
};

struct Request {
    static constexpr MessageType type = MessageType::Request;
    std::uint32_t requestId = 0;
    core::Command command;
};

struct BattleUpdate {
    core::Snapshot snapshot;
    std::vector<core::Event> events;
};

// Response only. Zero identifies a snapshot pushed after a host-local command.
inline constexpr std::uint32_t kHostUpdateId = 0;

struct Response {
    static constexpr MessageType type = MessageType::Response;
    std::uint32_t requestId = 0;
    core::StepCode code = core::StepCode::InternalError;
    std::uint32_t stateVersion = 0;
    // Only a successful response carries a snapshot and events.
    std::optional<BattleUpdate> update;
};

struct ChapterRequest {
    static constexpr MessageType type = MessageType::ChapterRequest;
    ChapterInput input;
    std::uint32_t serial = 0;
};

// Public progress plus only the guest's pending choices. No run deck, host offer or RNG.
struct ChapterSync {
    static constexpr MessageType type = MessageType::ChapterSync;
    std::uint32_t revision = 0;
    ChapterState state;
    std::optional<core::Snapshot> battle;
};

using Message = std::variant<Hello, HelloAck, Ready, BattleStart, Request, Response,
                             ChapterRequest, ChapterSync>;

enum class PayloadError {
    None,
    BadType,
    Truncated,
    TrailingBytes,
    InvalidField,
    BadSnapshotVersion,
    BadSnapshotChecksum,
};

struct DecodedMessage {
    PayloadError error;
    std::optional<Message> message;
};

// Translates a typed message to the payload of a frame. Frame headers remain
// the responsibility of EncodeFrame and FrameDecoder.
std::optional<Frame> EncodeMessage(std::uint32_t sequence, const Message& message);
DecodedMessage DecodeMessage(const Frame& frame);

}  // namespace net
