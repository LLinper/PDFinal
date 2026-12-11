#include "TestRunner.h"

#include "ProtocolFrame.h"
#include "core/Core.h"

namespace {

using net::Frame;
using net::FrameDecoder;
using net::FrameError;
using net::MessageType;

bool SameFrame(const Frame& actual, const Frame& expected) {
    return actual.type == expected.type && actual.sequence == expected.sequence &&
           actual.payload == expected.payload;
}

}  // namespace

void Test_Protocol_Header() {
    const Frame input{MessageType::Request, 0x12345678u, {0x00, 0xff}};
    const std::vector<std::uint8_t> expected{
        'P', 'D', 'F', 'N', static_cast<std::uint8_t>(core::kSnapshotVersion), 5,
        0x78, 0x56, 0x34, 0x12, 0x02, 0x00, 0x00, 0xff,
    };
    const auto encoded = net::EncodeFrame(input);
    CHECK(encoded && *encoded == expected);

    for (const auto type : {MessageType::Hello, MessageType::HelloAck, MessageType::Ready,
                            MessageType::BattleStart, MessageType::Request, MessageType::Response}) {
        const Frame message{type, 9, {}};
        const auto bytes = net::EncodeFrame(message);
        CHECK(bytes.has_value());
        if (!bytes) {
            return;
        }
        FrameDecoder decoder;
        std::vector<Frame> frames;
        CHECK(decoder.Feed(bytes->data(), bytes->size(), frames) == FrameError::None);
        CHECK(frames.size() == 1 && SameFrame(frames.front(), message));
        CHECK(decoder.EndOfInput() == FrameError::None);
    }
}

void Test_Protocol_Fragmentation() {
    const Frame message{MessageType::BattleStart, 0x01020304u, {1, 2, 3, 4}};
    const auto encoded = net::EncodeFrame(message);
    CHECK(encoded.has_value());
    if (!encoded) {
        return;
    }
    // Try every boundary in both the header and payload.
    for (std::size_t split = 1; split < encoded->size(); ++split) {
        FrameDecoder decoder;
        std::vector<Frame> frames;
        CHECK(decoder.Feed(encoded->data(), split, frames) == FrameError::None);
        CHECK(frames.empty());
        CHECK(decoder.EndOfInput() == FrameError::Truncated);
        CHECK(decoder.Feed(encoded->data() + split, encoded->size() - split, frames) ==
              FrameError::None);
        CHECK(frames.size() == 1 && SameFrame(frames.front(), message));
        CHECK(decoder.EndOfInput() == FrameError::None);
    }
}

void Test_Protocol_Coalescing() {
    const Frame first{MessageType::Hello, 1, {}};
    const Frame second{MessageType::Request, 2, {0, 2, 0}};
    const auto firstBytes = net::EncodeFrame(first);
    const auto secondBytes = net::EncodeFrame(second);
    CHECK(firstBytes && secondBytes);
    if (!firstBytes || !secondBytes) {
        return;
    }
    auto combined = *firstBytes;
    combined.insert(combined.end(), secondBytes->begin(), secondBytes->end());
    FrameDecoder decoder;
    std::vector<Frame> frames;
    CHECK(decoder.Feed(combined.data(), combined.size(), frames) == FrameError::None);
    CHECK(frames.size() == 2 && SameFrame(frames[0], first) && SameFrame(frames[1], second));
    CHECK(decoder.EndOfInput() == FrameError::None);

    FrameDecoder partial;
    frames.clear();
    CHECK(partial.Feed(combined.data(), combined.size() - 1, frames) == FrameError::None);
    CHECK(frames.size() == 1 && SameFrame(frames.front(), first));
    CHECK(partial.EndOfInput() == FrameError::Truncated);
    CHECK(partial.Feed(combined.data() + combined.size() - 1, 1, frames) == FrameError::None);
    CHECK(frames.size() == 2 && SameFrame(frames.back(), second));
    CHECK(partial.EndOfInput() == FrameError::None);
}

void Test_Protocol_InvalidHeader() {
    const auto valid = net::EncodeFrame(Frame{MessageType::Hello, 1, {}});
    CHECK(valid.has_value());
    if (!valid) {
        return;
    }
    auto bytes = *valid;
    std::vector<Frame> frames;
    bytes[0] ^= 1u;
    FrameDecoder badMagic;
    CHECK(badMagic.Feed(bytes.data(), bytes.size(), frames) == FrameError::BadMagic);
    CHECK(badMagic.Feed(valid->data(), valid->size(), frames) == FrameError::BadMagic);

    bytes = *valid;
    bytes[4] ^= 1u;
    FrameDecoder version;
    CHECK(version.Feed(bytes.data(), bytes.size(), frames) == FrameError::BadVersion);

    bytes = *valid;
    bytes[5] = 7;
    FrameDecoder type;
    CHECK(type.Feed(bytes.data(), bytes.size(), frames) == FrameError::BadType);
    CHECK(!net::EncodeFrame(Frame{static_cast<MessageType>(7), 0, {}}));
    CHECK(frames.empty());
}

void Test_Protocol_PayloadLimit() {
    Frame message{MessageType::Response, 1, std::vector<std::uint8_t>(net::kMaxFramePayload, 7)};
    const auto encoded = net::EncodeFrame(message);
    CHECK(encoded && encoded->size() == net::kFrameHeaderSize + net::kMaxFramePayload);
    if (!encoded) {
        return;
    }
    FrameDecoder decoder;
    std::vector<Frame> frames;
    CHECK(decoder.Feed(encoded->data(), encoded->size(), frames) == FrameError::None);
    CHECK(frames.size() == 1 && SameFrame(frames.front(), message));

    message.payload.push_back(1);
    CHECK(!net::EncodeFrame(message));

    auto oversized = *encoded;
    oversized[10] = 0x61;  // 60001 = 0xea61, little endian.
    oversized[11] = 0xea;
    FrameDecoder tooLarge;
    frames.clear();
    CHECK(tooLarge.Feed(oversized.data(), net::kFrameHeaderSize, frames) ==
          FrameError::PayloadTooLarge);
    CHECK(frames.empty());
}
