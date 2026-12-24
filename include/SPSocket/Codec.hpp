#pragma once

#include <cstdint>
#include <optional>
#include <span>

#include "SPSocket/Header.hpp"

namespace sps {

/// Message-processing status codes, separate from native socket errors.
inline constexpr int kStatusInvalidMessage = 0x3e9;
inline constexpr int kStatusInvalidState = 0x3ea;

/// Frame encoding mode. Use the receive function for the sender's direction.
enum class Transform {
    Legacy,
    WindowsClient,
};

/// Checks total frame bytes, including the header. Does not inspect the frame.
constexpr bool is_valid_size(std::size_t size) noexcept {
    return size >= kMinFrameSize && size <= kMaxFrameSize && size % 4 == 0;
}

/// Advances a message state value; the unseeded sentinel is unchanged.
constexpr std::int32_t next_state(std::int32_t current) noexcept {
    if (current == kStateUnseeded) return current;
    const auto mixed = static_cast<std::int32_t>((~static_cast<std::uint32_t>(current) + 0x14fbu) * 31u);
    return mixed ^ (mixed >> 16);
}

/// Returns true if the header marker is invalid. Does not check other fields.
constexpr bool check_error(const MessageHeader& header) noexcept {
    return header.thirdField != kThirdField;
}

/// Compares the stored and computed checksums of a complete plaintext frame.
/// Returns false for invalid lengths or a mismatch; does not validate type or marker.
bool check_checksum(std::span<const std::uint8_t> frame) noexcept;

/// Computes a wire checksum without modifying the plaintext frame. Returns
/// `nullopt` for an invalid frame length or a size field that disagrees with it.
std::optional<std::int32_t> compute_checksum(std::span<const std::uint8_t> frame) noexcept;

/// Writes the checksum and encodes a complete plaintext frame in place for
/// sending. Returns false without modifying the span if its size is invalid
/// or does not match the header's size field.
bool encrypt_frame(std::span<std::uint8_t> frame, Transform transform) noexcept;

/// Decodes a client frame with a known transform and validates size, marker,
/// type, and checksum. On success, replaces the bytes with plaintext and
/// returns its header. On failure, returns `nullopt` and leaves bytes unchanged.
std::optional<MessageHeader> decrypt_frame(std::span<std::uint8_t> frame, Transform transform) noexcept;

/// Decodes a server frame, with the same validation and buffer contract as
/// `decrypt_frame()`. Use this direction for frames from `ServerConnection`.
std::optional<MessageHeader> decrypt_server_frame(std::span<std::uint8_t> frame, Transform transform) noexcept;

/// Tries `Legacy` and then `WindowsClient` with `decrypt_frame()`. If provided,
/// `detected` is assigned only on success. These receive helpers do not track
/// connection state.
std::optional<MessageHeader> detect_and_decrypt_client_frame(
    std::span<std::uint8_t> frame, Transform* detected = nullptr) noexcept;

}  // namespace sps
