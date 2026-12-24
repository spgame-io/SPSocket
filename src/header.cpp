#include "SPSocket/Header.hpp"

#include <cstring>

namespace sps {
namespace {

std::int32_t read_le(std::span<const std::uint8_t, 4> bytes) noexcept {
    const auto value = static_cast<std::uint32_t>(bytes[0]) |
                       (static_cast<std::uint32_t>(bytes[1]) << 8) |
                       (static_cast<std::uint32_t>(bytes[2]) << 16) |
                       (static_cast<std::uint32_t>(bytes[3]) << 24);
    return static_cast<std::int32_t>(value);
}

void write_le(std::span<std::uint8_t, 4> bytes, std::int32_t value) noexcept {
    const auto word = static_cast<std::uint32_t>(value);
    bytes[0] = static_cast<std::uint8_t>(word);
    bytes[1] = static_cast<std::uint8_t>(word >> 8);
    bytes[2] = static_cast<std::uint8_t>(word >> 16);
    bytes[3] = static_cast<std::uint8_t>(word >> 24);
}

}  // namespace

MessageHeaderBytes encode_header(const MessageHeader& header) noexcept {
    // Serialize each field explicitly rather than copying the struct's memory.
    MessageHeaderBytes bytes{};
    write_le(std::span{bytes}.subspan<0, 4>(), header.size);
    write_le(std::span{bytes}.subspan<4, 4>(), header.type);
    write_le(std::span{bytes}.subspan<8, 4>(), header.thirdField);
    write_le(std::span{bytes}.subspan<12, 4>(), header.checksum);
    write_le(std::span{bytes}.subspan<16, 4>(), header.state);
    return bytes;
}

std::optional<MessageHeader> decode_header(std::span<const std::uint8_t> bytes) noexcept {
    if (bytes.size() < kMessageHeaderSize) return std::nullopt;
    MessageHeader header;
    header.size = read_le(bytes.subspan<0, 4>());
    header.type = read_le(bytes.subspan<4, 4>());
    header.thirdField = read_le(bytes.subspan<8, 4>());
    header.checksum = read_le(bytes.subspan<12, 4>());
    header.state = read_le(bytes.subspan<16, 4>());
    return header;
}

}  // namespace sps
