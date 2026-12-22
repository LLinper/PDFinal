#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace net {

inline constexpr std::size_t kFrameHeaderSize = 12;
inline constexpr std::size_t kMaxFramePayload = 60000;

enum class MessageType : std::uint8_t {
    Hello = 1,
    HelloAck,
    Ready,
    BattleStart,
    Request,
    Response,
    ChapterRequest = 16,
    ChapterSync,
};

struct Frame {
    MessageType type = MessageType::Hello;
    std::uint32_t sequence = 0;  // Header sequence, distinct from a request ID.
    std::vector<std::uint8_t> payload;
};

// Handles framing only. Message-specific fields are encoded separately.
std::optional<std::vector<std::uint8_t>> EncodeFrame(const Frame& frame);

enum class FrameError {
    None,
    BadMagic,
    BadVersion,
    BadType,
    PayloadTooLarge,
    Truncated,
};

class FrameDecoder {
public:
    // One decoder per TCP connection. Append complete frames to output.
    // A malformed header is terminal. Close the connection on error.
    FrameError Feed(const std::uint8_t* bytes, std::size_t size, std::vector<Frame>& output);

    // Call when recv signals EOF, to distinguish a clean close from a partial frame.
    FrameError EndOfInput() const;

private:
    FrameError ReadHeader();

    std::array<std::uint8_t, kFrameHeaderSize> header_{};
    std::size_t headerSize_ = 0;
    std::size_t payloadSize_ = 0;
    Frame pending_;
    FrameError error_ = FrameError::None;
};

}  // namespace net
