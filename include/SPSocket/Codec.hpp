#pragma once

#include <cstdint>
#include <optional>
#include <span>

#include "SPSocket/Header.hpp"

namespace sps {

enum class Transform {
    Legacy,
    WindowsClient,
};

constexpr bool is_valid_size(std::size_t size) noexcept {
    return size >= kMinFrameSize && size <= kMaxFrameSize && size % 4 == 0;
}

constexpr std::int32_t next_state(std::int32_t current) noexcept {
    if (current == kStateUnseeded) return current;
    const auto mixed = static_cast<std::int32_t>((~static_cast<std::uint32_t>(current) + 0x14fbu) * 31u);
    return mixed ^ (mixed >> 16);
}

// The checksum zeroes the checksum field, hashes the frame with MD5 and XORs
// the four little-endian digest words. It is a wire checksum, not authentication.
std::optional<std::int32_t> compute_checksum(std::span<const std::uint8_t> frame) noexcept;

// Fills the checksum field and applies the selected server-to-client transform.
// The frame must already contain its complete header and payload.
bool encrypt_frame(std::span<std::uint8_t> frame, Transform transform) noexcept;

// Server-side receive: decrypts a client frame for a known transform and
// validates size, magic, type, and checksum. On failure the frame is unchanged.
std::optional<MessageHeader> decrypt_frame(std::span<std::uint8_t> frame, Transform transform) noexcept;

// Client-side receive: decrypts a server frame. WindowsClient is identical to
// decrypt_frame; Legacy uses the client-side inverse of the server send path.
std::optional<MessageHeader> decrypt_server_frame(std::span<std::uint8_t> frame, Transform transform) noexcept;

// Decrypts a client frame, trying Legacy then WindowsClient. This mirrors the
// recovered server behavior and reports the transform that validated.
std::optional<MessageHeader> detect_and_decrypt_client_frame(
    std::span<std::uint8_t> frame, Transform* detected = nullptr) noexcept;

}  // namespace sps
