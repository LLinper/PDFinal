#include "ProtocolFrame.h"

#include <algorithm>
#include <limits>
#include <utility>

#include "core/Core.h"

namespace net {
namespace {

constexpr std::array<std::uint8_t, 4> kMagic{'P', 'D', 'F', 'N'};
constexpr std::size_t kVersionIndex = kMagic.size();
constexpr std::size_t kTypeIndex = kVersionIndex + 1;
constexpr std::size_t kSequenceIndex = kTypeIndex + 1;
constexpr std::size_t kLengthIndex = kSequenceIndex + sizeof(std::uint32_t);

static_assert(kLengthIndex + sizeof(std::uint16_t) == kFrameHeaderSize);
static_assert(core::kSnapshotVersion <= std::numeric_limits<std::uint8_t>::max());
static_assert(kMaxFramePayload <= std::numeric_limits<std::uint16_t>::max());
constexpr auto kProtocolVersion = static_cast<std::uint8_t>(core::kSnapshotVersion);

bool IsMessageType(std::uint8_t value) {
    return value == static_cast<std::uint8_t>(MessageType::ChapterRequest) ||
           value == static_cast<std::uint8_t>(MessageType::ChapterSync) ||
           (value >= static_cast<std::uint8_t>(MessageType::Hello) &&
            value <= static_cast<std::uint8_t>(MessageType::Response));
}

void WriteLittleEndian(std::uint8_t* bytes, std::size_t width, std::uint32_t value) {
    for (std::size_t i = 0; i < width; ++i) {
        bytes[i] = static_cast<std::uint8_t>(value & 0xffu);
        value >>= 8;
    }
}

std::uint32_t ReadLittleEndian(const std::uint8_t* bytes, std::size_t width) {
    std::uint32_t value = 0;
    for (std::size_t i = 0; i < width; ++i) {
        value |= static_cast<std::uint32_t>(bytes[i]) << (8 * i);
    }
    return value;
}

}  // namespace

std::optional<std::vector<std::uint8_t>> EncodeFrame(const Frame& frame) {
    const auto type = static_cast<std::uint8_t>(frame.type);
    if (!IsMessageType(type) || frame.payload.size() > kMaxFramePayload) {
        return std::nullopt;
    }

    std::vector<std::uint8_t> encoded(kFrameHeaderSize + frame.payload.size());
    std::copy(kMagic.begin(), kMagic.end(), encoded.begin());
    encoded[kVersionIndex] = kProtocolVersion;
    encoded[kTypeIndex] = type;
    WriteLittleEndian(encoded.data() + kSequenceIndex, sizeof(std::uint32_t), frame.sequence);
    WriteLittleEndian(encoded.data() + kLengthIndex, sizeof(std::uint16_t),
                      static_cast<std::uint32_t>(frame.payload.size()));
    std::copy(frame.payload.begin(), frame.payload.end(), encoded.data() + kFrameHeaderSize);
    return encoded;
}

FrameError FrameDecoder::ReadHeader() {
    if (!std::equal(kMagic.begin(), kMagic.end(), header_.begin())) {
        return FrameError::BadMagic;
    }
    if (header_[kVersionIndex] != kProtocolVersion) {
        return FrameError::BadVersion;
    }
    if (!IsMessageType(header_[kTypeIndex])) {
        return FrameError::BadType;
    }

    payloadSize_ = ReadLittleEndian(header_.data() + kLengthIndex, sizeof(std::uint16_t));
    if (payloadSize_ > kMaxFramePayload) {
        return FrameError::PayloadTooLarge;
    }
    pending_.type = static_cast<MessageType>(header_[kTypeIndex]);
    pending_.sequence =
        ReadLittleEndian(header_.data() + kSequenceIndex, sizeof(std::uint32_t));
    pending_.payload.reserve(payloadSize_);
    return FrameError::None;
}

FrameError FrameDecoder::Feed(const std::uint8_t* bytes, std::size_t size,
                              std::vector<Frame>& output) {
    if (error_ != FrameError::None) {
        return error_;
    }

    while (size != 0) {
        if (headerSize_ < kFrameHeaderSize) {
            const std::size_t count = std::min(size, kFrameHeaderSize - headerSize_);
            std::copy_n(bytes, count, header_.data() + headerSize_);
            bytes += count;
            size -= count;
            headerSize_ += count;
            if (headerSize_ != kFrameHeaderSize) {
                break;
            }
            error_ = ReadHeader();
            if (error_ != FrameError::None) {
                return error_;
            }
        }

        const std::size_t count = std::min(size, payloadSize_ - pending_.payload.size());
        pending_.payload.insert(pending_.payload.end(), bytes, bytes + count);
        bytes += count;
        size -= count;

        if (pending_.payload.size() == payloadSize_) {
            output.push_back(std::move(pending_));
            pending_ = Frame{};
            headerSize_ = 0;
        }
    }

    return FrameError::None;
}

FrameError FrameDecoder::EndOfInput() const {
    if (error_ != FrameError::None) {
        return error_;
    }
    return headerSize_ == 0 ? FrameError::None : FrameError::Truncated;
}

}  // namespace net
