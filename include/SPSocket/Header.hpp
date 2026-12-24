#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace sps {

inline constexpr std::size_t kMessageHeaderSize = 20;
inline constexpr std::size_t kMinFrameSize = kMessageHeaderSize;
inline constexpr std::size_t kMaxFrameSize = 0x4014;
/// Published size constant in bytes; `UdpSocket` does not use it as a limit.
inline constexpr std::size_t kMaxDatagramSize = 4096;
inline constexpr std::int32_t kThirdField = 11036;
inline constexpr std::int32_t kClientSeed = 41;
inline constexpr std::int32_t kServerSeed = 1000;
inline constexpr std::int32_t kStateUnseeded = -1;

/// Fields of a frame header after decoding from bytes.
struct MessageHeader {
    std::int32_t size = 0;  ///< Total frame bytes, including the header.
    std::int32_t type = 0;  ///< Message type; validated receive paths require a positive value.
    std::int32_t thirdField = kThirdField;  ///< Frame marker.
    std::int32_t checksum = 0;             ///< Wire checksum field.
    std::int32_t state = kStateUnseeded;   ///< Protocol state carried by this frame.
};

static_assert(sizeof(MessageHeader) == kMessageHeaderSize);
static_assert(offsetof(MessageHeader, checksum) == 12);
static_assert(offsetof(MessageHeader, state) == 16);

using MessageHeaderBytes = std::array<std::uint8_t, kMessageHeaderSize>;

/// Serializes the fields as five little-endian words without validating values.
MessageHeaderBytes encode_header(const MessageHeader& header) noexcept;
/// Reads the first `kMessageHeaderSize` bytes, or returns `nullopt` if shorter.
/// This does not validate field values or the presence of the declared payload.
std::optional<MessageHeader> decode_header(std::span<const std::uint8_t> bytes) noexcept;

}  // namespace sps
