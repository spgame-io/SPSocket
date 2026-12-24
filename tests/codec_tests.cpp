#include <gtest/gtest.h>

#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <span>
#include <string_view>
#include <vector>

#include "SPSocket/Codec.hpp"
#include "SPSocket/Header.hpp"
#include "SPSocket/ServerConnection.hpp"

namespace {

using namespace sps;

std::vector<std::uint8_t> from_hex(std::string_view hex) {
    const auto nibble = [](char c) { return c <= '9' ? c - '0' : c - 'a' + 10; };
    std::vector<std::uint8_t> bytes;
    for (std::size_t i = 0; i < hex.size(); i += 2) {
        bytes.push_back(static_cast<std::uint8_t>(16 * nibble(hex[i]) + nibble(hex[i + 1])));
    }
    return bytes;
}

std::array<std::uint8_t, 20> plain_header(std::int32_t size, std::int32_t type, std::int32_t state) {
    const auto bytes = encode_header(MessageHeader{size, type, kThirdField, 0, state});
    return bytes;
}

}  // namespace

TEST(SpSocketCodec, HeaderLayoutAndReferenceChecksum) {
    // Pin the header layout and a known result independently of a round trip.
    static_assert(sizeof(MessageHeader) == 20);
    static_assert(offsetof(MessageHeader, checksum) == 12);
    static_assert(offsetof(MessageHeader, state) == 16);

    const auto header = plain_header(20, 10517, -1);
    EXPECT_EQ(compute_checksum(header), 0x6e106b47);
    EXPECT_EQ(next_state(-1), -1);
    EXPECT_EQ(next_state(1000), 135468);
    EXPECT_EQ(next_state(135468), 4033072);
}

TEST(SpSocketCodec, LegacyServerVectors) {
    // Use separate inbound and outbound fixtures because the direction matters.
    auto server = plain_header(20, 10517, -1);
    const auto expected_server = from_hex("14000000f41d6c74dc2d8c94a64f2d87040c141c");
    ASSERT_TRUE(encrypt_frame(server, Transform::Legacy));
    EXPECT_EQ(std::vector(server.begin(), server.end()), expected_server);

    auto client = from_hex("140000006b8b3d3e1f97393af191b5ab30313233");
    const auto header = decrypt_frame(client, Transform::Legacy);
    ASSERT_TRUE(header);
    EXPECT_EQ(header->checksum, 0x6e106b47);
    EXPECT_EQ(header->type, 10517);
}

TEST(SpSocketCodec, WindowsClientTransform) {
    auto bytes = plain_header(20, 10517, 41);
    const auto plain = bytes;
    ASSERT_TRUE(encrypt_frame(bytes, Transform::WindowsClient));
    for (std::size_t i = 4; i < bytes.size(); ++i) {
        if (i >= offsetof(MessageHeader, checksum) && i < offsetof(MessageHeader, checksum) + 4) continue;
        EXPECT_EQ(bytes[i], static_cast<std::uint8_t>(~std::rotl(plain[i], 3)));
    }
    Transform detected = Transform::Legacy;
    const auto header = detect_and_decrypt_client_frame(bytes, &detected);
    ASSERT_TRUE(header);
    EXPECT_EQ(detected, Transform::WindowsClient);
    EXPECT_EQ(header->state, 41);
    EXPECT_EQ(compute_checksum(bytes), header->checksum);
}

TEST(SpSocketCodec, RejectsInvalidSizesAndCorruption) {
    for (const auto size : {std::size_t{0}, std::size_t{1}, std::size_t{4}, std::size_t{19},
                            std::size_t{21}, std::size_t{0x4015}, std::size_t{0x4020}}) {
        std::vector<std::uint8_t> bytes(size);
        EXPECT_FALSE(compute_checksum(bytes));
        EXPECT_FALSE(detect_and_decrypt_client_frame(bytes));
    }
    auto bytes = plain_header(20, 10517, -1);
    ASSERT_TRUE(encrypt_frame(bytes, Transform::WindowsClient));
    bytes.back() ^= 1;
    EXPECT_FALSE(detect_and_decrypt_client_frame(bytes));
}

TEST(SpSocketServerConnection, ParsesFragmentedAndCoalescedWindowsFrames) {
    ServerConnection connection;
    auto join = plain_header(20, 17153, 41);
    ASSERT_TRUE(encrypt_frame(join, Transform::WindowsClient));
    auto next = plain_header(20, 17271, next_state(41));
    ASSERT_TRUE(encrypt_frame(next, Transform::WindowsClient));

    std::vector<std::uint8_t> stream(join.begin(), join.end());
    stream.insert(stream.end(), next.begin(), next.end());
    // Split the length prefix, then feed the first frame's tail and the next
    // complete frame together.
    ASSERT_TRUE(connection.feed(std::span(stream).first(2)));
    EXPECT_FALSE(connection.has_frame());
    ASSERT_TRUE(connection.feed(std::span(stream).subspan(2, 15)));
    EXPECT_FALSE(connection.has_frame());
    ASSERT_TRUE(connection.feed(std::span(stream).subspan(17)));
    ASSERT_TRUE(connection.has_frame());
    EXPECT_EQ(connection.pop_frame().size(), 20u);
    ASSERT_TRUE(connection.has_frame());
    EXPECT_EQ(connection.pop_frame().size(), 20u);
    EXPECT_EQ(connection.transform(), Transform::WindowsClient);
    EXPECT_EQ(connection.receive_state(), next_state(next_state(41)));
}

TEST(SpSocketServerConnection, QueuesStatesAndDrainsPartialWrites) {
    ServerConnection connection;
    auto response = plain_header(20, 17271, -1);
    ASSERT_TRUE(connection.queue_message(response));
    ASSERT_TRUE(connection.has_pending_write());
    EXPECT_EQ(connection.send_state(), next_state(kServerSeed));
    auto wire = std::vector(connection.front_write().begin(), connection.front_write().end());
    const auto expected_state = kServerSeed;
    EXPECT_EQ(connection.queued_frames(), 1u);
    // A partial write leaves the unwritten suffix of this frame at the front.
    connection.consume_write(10);
    EXPECT_EQ(connection.front_write().size(), 10u);
    connection.consume_write(10);
    EXPECT_FALSE(connection.has_pending_write());
    EXPECT_EQ(connection.pending_bytes(), 0u);
    EXPECT_EQ(connection.receive_state(), connection.send_state());

    auto decoded = wire;
    const auto header = decrypt_server_frame(decoded, Transform::Legacy);
    ASSERT_TRUE(header);
    EXPECT_EQ(header->state, expected_state);
    EXPECT_EQ(header->type, 17271);
}
