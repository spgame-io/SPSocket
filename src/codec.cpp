#include "SPSocket/Codec.hpp"

#include "md5.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstring>

namespace sps {
namespace {

constexpr std::size_t kChecksumOffset = offsetof(MessageHeader, checksum);

void decrypt_legacy(std::span<std::uint8_t> frame) noexcept {
    for (std::size_t i = 4; i < frame.size(); ++i) {
        const auto b = static_cast<std::uint8_t>((frame[i] ^ 0x3c) - (i - 4));
        frame[i] = static_cast<std::uint8_t>(~std::rotr(b, 3));
    }
}

void decrypt_windows(std::span<std::uint8_t> frame) noexcept {
    for (std::size_t i = 4; i < frame.size(); ++i) {
        frame[i] = static_cast<std::uint8_t>(~std::rotr(frame[i], 3));
    }
}

void decrypt_legacy_server_send(std::span<std::uint8_t> frame) noexcept {
    for (std::size_t i = 4; i < frame.size(); ++i) {
        const auto b = static_cast<std::uint8_t>(~frame[i]);
        frame[i] = static_cast<std::uint8_t>((std::rotr(b, 3) + (i - 4)) ^ 0x74);
    }
}

bool valid_header(const std::span<std::uint8_t> frame, MessageHeader& header) noexcept {
    const auto decoded = decode_header(frame);
    if (!decoded || decoded->thirdField != kThirdField || decoded->type <= 0 ||
        decoded->size != static_cast<std::int32_t>(frame.size())) {
        return false;
    }
    header = *decoded;
    const auto checksum = compute_checksum(frame);
    return checksum && *checksum == header.checksum;
}

bool decrypt_candidate(std::span<std::uint8_t> frame, Transform transform,
                       MessageHeader& header) noexcept {
    // Keep the caller's frame intact until a candidate passes validation.
    std::array<std::uint8_t, kMaxFrameSize> candidate{};
    std::memcpy(candidate.data(), frame.data(), frame.size());
    const auto view = std::span(candidate.data(), frame.size());
    if (transform == Transform::Legacy) {
        decrypt_legacy(view);
    } else {
        decrypt_windows(view);
    }
    if (!valid_header(view, header)) return false;
    std::memcpy(frame.data(), candidate.data(), frame.size());
    return true;
}

}  // namespace

std::optional<std::int32_t> compute_checksum(std::span<const std::uint8_t> frame) noexcept {
    if (!is_valid_size(frame.size())) return std::nullopt;
    const auto header = decode_header(frame);
    if (!header || header->size != static_cast<std::int32_t>(frame.size())) return std::nullopt;

    std::array<std::uint8_t, kMaxFrameSize> copy{};
    std::memcpy(copy.data(), frame.data(), frame.size());
    std::memset(copy.data() + kChecksumOffset, 0, sizeof(std::int32_t));
    const auto digest = detail::md5(std::span(copy).first(frame.size()));
    std::int32_t words[4];
    std::memcpy(words, digest.data(), sizeof(words));
    return words[0] ^ words[1] ^ words[2] ^ words[3];
}

bool check_checksum(std::span<const std::uint8_t> frame) noexcept {
    const auto header = decode_header(frame);
    if (!header || header->size != static_cast<std::int32_t>(frame.size())) return false;
    const auto checksum = compute_checksum(frame);
    return checksum && *checksum == header->checksum;
}

bool encrypt_frame(std::span<std::uint8_t> frame, Transform transform) noexcept {
    if (!is_valid_size(frame.size())) return false;
    const auto checksum = compute_checksum(frame);
    if (!checksum) return false;
    const auto header = decode_header(frame);
    if (!header || header->size != static_cast<std::int32_t>(frame.size())) return false;
    const auto encoded = encode_header(MessageHeader{header->size, header->type, header->thirdField,
                                                      *checksum, header->state});
    std::memcpy(frame.data(), encoded.data(), encoded.size());
    for (std::size_t i = 4; i < frame.size(); ++i) {
        if (transform == Transform::WindowsClient) {
            frame[i] = static_cast<std::uint8_t>(~std::rotl(frame[i], 3));
        } else {
            const auto b = static_cast<std::uint8_t>((frame[i] ^ 0x74) - (i - 4));
            frame[i] = static_cast<std::uint8_t>(~std::rotl(b, 3));
        }
    }
    return true;
}

std::optional<MessageHeader> decrypt_frame(std::span<std::uint8_t> frame, Transform transform) noexcept {
    if (!is_valid_size(frame.size())) return std::nullopt;
    MessageHeader header;
    if (!decrypt_candidate(frame, transform, header)) return std::nullopt;
    return header;
}

std::optional<MessageHeader> decrypt_server_frame(std::span<std::uint8_t> frame,
                                                  Transform transform) noexcept {
    if (!is_valid_size(frame.size())) return std::nullopt;
    std::array<std::uint8_t, kMaxFrameSize> candidate{};
    std::memcpy(candidate.data(), frame.data(), frame.size());
    const auto view = std::span(candidate.data(), frame.size());
    if (transform == Transform::Legacy) {
        decrypt_legacy_server_send(view);
    } else {
        decrypt_windows(view);
    }
    MessageHeader header;
    if (!valid_header(view, header)) return std::nullopt;
    std::memcpy(frame.data(), candidate.data(), frame.size());
    return header;
}

std::optional<MessageHeader> detect_and_decrypt_client_frame(std::span<std::uint8_t> frame,
                                                             Transform* detected) noexcept {
    if (!is_valid_size(frame.size())) return std::nullopt;
    if (auto header = decrypt_frame(frame, Transform::Legacy)) {
        if (detected) *detected = Transform::Legacy;
        return header;
    }
    if (auto header = decrypt_frame(frame, Transform::WindowsClient)) {
        if (detected) *detected = Transform::WindowsClient;
        return header;
    }
    return std::nullopt;
}

}  // namespace sps
