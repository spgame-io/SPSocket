#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <thread>
#include <vector>

#include "SPSocket/Buffers.hpp"
#include "SPSocket/ClientTcpConnection.hpp"
#include "SPSocket/Codec.hpp"
#include "SPSocket/ConnectionContext.hpp"
#include "SPSocket/Header.hpp"
#include "SPSocket/ServerConnection.hpp"
#include "SPSocket/SocketError.hpp"
#include "SPSocket/TcpServer.hpp"
#include "SPSocket/TcpSocket.hpp"
#include "SPSocket/UdpSocket.hpp"

namespace {

using namespace sps;

std::vector<std::uint8_t> plain_frame(std::int32_t size, std::int32_t type, std::int32_t state) {
    std::vector<std::uint8_t> frame(static_cast<std::size_t>(size), 0);
    const auto header = encode_header(MessageHeader{size, type, kThirdField, 0, state});
    std::copy(header.begin(), header.end(), frame.begin());
    return frame;
}

// The predicate can drive nonblocking I/O; each test checks the outcome after polling.
void wait_until(const std::function<bool()>& condition, int attempts = 500) {
    for (int i = 0; i < attempts && !condition(); ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}

bool write_all(TcpSocket& socket, std::span<const std::uint8_t> bytes) {
    std::size_t offset = 0;
    wait_until([&] {
        if (offset == bytes.size()) return true;
        const auto [result, count] = socket.write(bytes.subspan(offset));
        if (result == SocketIo::Retry) return false;
        if (result != SocketIo::Progress) return true;
        offset += count;
        return offset == bytes.size();
    });
    return offset == bytes.size();
}

bool connect_loopback(TcpSocket& socket, std::uint16_t port) {
    auto status = socket.open("127.0.0.1", port);
    wait_until([&] {
        if (status == SocketConnect::Pending) status = socket.poll_connect();
        return status != SocketConnect::Pending;
    });
    return status == SocketConnect::Connected;
}

}  // namespace

TEST(SpSocketTransport, MessageErrorAndChecksumHelpers) {
    MessageHeader header{20, 10517, kThirdField, 0, -1};
    EXPECT_FALSE(check_error(header));
    header.thirdField = 0;
    EXPECT_TRUE(check_error(header));

    auto frame = plain_frame(20, 10517, -1);
    EXPECT_FALSE(check_checksum(frame));
    const auto checksum = compute_checksum(frame);
    ASSERT_TRUE(checksum);
    frame[12] = static_cast<std::uint8_t>(*checksum);
    frame[13] = static_cast<std::uint8_t>(*checksum >> 8);
    frame[14] = static_cast<std::uint8_t>(*checksum >> 16);
    frame[15] = static_cast<std::uint8_t>(*checksum >> 24);
    EXPECT_TRUE(check_checksum(frame));
}

TEST(SpSocketTransport, RecvBufferParsesAndShiftsFrames) {
    RecvBuffer buffer;
    buffer.init();
    EXPECT_EQ(buffer.current_buffer_size(), static_cast<int>(RecvBuffer::kCapacity));
    EXPECT_EQ(buffer.received_size(), 0);
    EXPECT_FALSE(buffer.is_all_recv_msg());

    auto first = plain_frame(20, 1, 41);
    auto second = plain_frame(24, 2, 42);
    std::memcpy(buffer.buffer_ptr(), first.data(), first.size());
    buffer.update_recv_data(first.size());
    EXPECT_EQ(buffer.received_size(), 20);
    EXPECT_TRUE(buffer.is_all_recv_msg());
    EXPECT_EQ(buffer.current_buffer_size(), static_cast<int>(RecvBuffer::kCapacity) - 20);
    EXPECT_EQ(buffer.msg_ptr(), buffer.data().data());

    // Committing a second frame before consuming the first tests compaction.
    std::memcpy(buffer.buffer_ptr(), second.data(), second.size());
    buffer.update_recv_data(second.size());
    EXPECT_EQ(buffer.received_size(), 44);
    buffer.update_buffer();
    EXPECT_EQ(buffer.received_size(), 24);
    EXPECT_TRUE(buffer.is_all_recv_msg());
    EXPECT_EQ(std::memcmp(buffer.msg_ptr(), second.data(), second.size()), 0);
    buffer.update_buffer();
    EXPECT_EQ(buffer.received_size(), 0);
    EXPECT_FALSE(buffer.is_all_recv_msg());
}

TEST(SpSocketTransport, SendBufferEnforcesCapacityAndOrder) {
    SendBuffer buffer;
    buffer.init();
    EXPECT_EQ(buffer.rest_count(), 0);
    EXPECT_FALSE(buffer.is_blocked());

    std::vector<std::uint8_t> bytes(SendBuffer::kCapacity);
    for (std::size_t i = 0; i < bytes.size(); ++i) bytes[i] = static_cast<std::uint8_t>(i);
    EXPECT_TRUE(buffer.enqueue(bytes));
    EXPECT_EQ(buffer.rest_count(), static_cast<int>(SendBuffer::kCapacity));
    EXPECT_FALSE(buffer.enqueue(std::span<const std::uint8_t>(bytes).first(1)));

    // The application flag does not prevent draining or refilling the queue.
    buffer.set_blocked(true);
    EXPECT_TRUE(buffer.is_blocked());
    EXPECT_EQ(buffer.dequeue(10), static_cast<int>(SendBuffer::kCapacity) - 10);
    EXPECT_EQ(buffer.queue_ptr()[0], 10);
    EXPECT_TRUE(buffer.enqueue(std::span<const std::uint8_t>(bytes).first(10)));
    EXPECT_EQ(buffer.rest_count(), static_cast<int>(SendBuffer::kCapacity));
    buffer.dequeue(SendBuffer::kCapacity);
    EXPECT_EQ(buffer.rest_count(), 0);
    buffer.clear();
    EXPECT_FALSE(buffer.is_blocked());
}

TEST(SpSocketTransport, ConnectionContextLifecycleAndRateLimit) {
    ConnectionContext context;
    EXPECT_FALSE(context.is_valid());
    EXPECT_FALSE(context.is_exist());

    context.new_object(0x1234, 3);
    EXPECT_TRUE(context.is_valid());
    EXPECT_TRUE(context.is_exist());
    EXPECT_EQ(context.socket(), static_cast<std::uintptr_t>(0x1234));
    EXPECT_EQ(context.send_server_state(), -1);
    EXPECT_EQ(context.receive_server_state(), -1);
    EXPECT_EQ(context.received_message_count(), 0);
    EXPECT_EQ(context.send_buffer().rest_count(), 0);
    EXPECT_EQ(context.recv_buffer().received_size(), 0);

    // Synthetic milliseconds cover the threshold and window reset without sleeping.
    EXPECT_TRUE(context.update_message_count(0));
    EXPECT_EQ(context.received_message_count(), 1);
    EXPECT_TRUE(context.update_message_count(0));
    EXPECT_EQ(context.received_message_count(), 2);
    EXPECT_FALSE(context.update_message_count(0));
    EXPECT_EQ(context.received_message_count(), 3);
    EXPECT_TRUE(context.update_message_count(1000));
    EXPECT_EQ(context.received_message_count(), 1);

    context.set_send_server_state(1000);
    context.advance_send_server_state();
    EXPECT_EQ(context.send_server_state(), 135468);
    context.add_magic_token();
    EXPECT_EQ(context.magic_token_count(), 1);
    context.delete_object();
    EXPECT_FALSE(context.is_valid());
    context.init_state();
    EXPECT_EQ(context.send_server_state(), -1);
}

TEST(SpSocketTransport, FormatsKnownAndUnknownSocketErrors) {
    EXPECT_EQ(socket_error_name(kWsaEwouldblock), "WSAEWOULDBLOCK");
    EXPECT_EQ(socket_error_name(kWsaEconnreset), "WSAECONNRESET");
    EXPECT_EQ(socket_error_name(kWsaEaddrnotavail), "WSAEADDRNOTAVAIL");
    EXPECT_EQ(socket_error_text(kWsaEwouldblock), "CheckSocketError:WSAEWOULDBLOCK");
    EXPECT_EQ(socket_error_text(12345), "CheckSocketError: Exception (12345)");
}

#ifdef _WIN32
TEST(SpSocketTransport, TcpListenerRejectsConflictingBind) {
    TcpListener listener;
    ASSERT_TRUE(listener.open("127.0.0.1", 0));
    ASSERT_NE(listener.local_port(), 0);
    TcpListener conflicting;
    EXPECT_FALSE(conflicting.open("127.0.0.1", listener.local_port()));
}
#endif

TEST(SpSocketTransport, UdpSocketValidatesReplayAndChecksum) {
    UdpSocket server;
    UdpSocket client;
    ASSERT_TRUE(server.open(0));
    ASSERT_TRUE(client.open(0));
    const auto port = server.local_port();
    ASSERT_NE(port, 0);

    const std::vector<std::uint8_t> oversized(65507 + 1);
    EXPECT_FALSE(client.send_raw("127.0.0.1", port, oversized));

    auto frame = plain_frame(20, 123, 41);
    auto wire = frame;
    ASSERT_TRUE(encrypt_frame(wire, Transform::WindowsClient));
    ASSERT_TRUE(client.send_raw("127.0.0.1", port, wire));

    std::optional<UdpDatagram> received;
    wait_until([&] {
        received = server.receive_frame();
        return received.has_value();
    });
    ASSERT_TRUE(received);
    EXPECT_EQ(received->peer.ip, "127.0.0.1");
    EXPECT_EQ(received->peer.port, client.local_port());
    EXPECT_TRUE(check_checksum(received->frame));
    const auto received_header = decode_header(received->frame);
    ASSERT_TRUE(received_header);
    EXPECT_EQ(received_header->type, 123);
    EXPECT_EQ(received_header->state, 41);
    EXPECT_EQ(server.receive_state(), 41);
    EXPECT_EQ(server.last_accepted().port, client.local_port());

    std::vector<int> errors;
    server.on_error = [&errors](int code) { errors.push_back(code); };

    ASSERT_TRUE(client.send_raw("127.0.0.1", port, wire));
    wait_until([&] {
        (void)server.receive_frame();
        return errors.size() >= 1u;
    });
    ASSERT_EQ(errors.size(), 1u);
    EXPECT_EQ(errors[0], kMessageErrorState);

    auto bad = frame;
    ASSERT_TRUE(encrypt_frame(bad, Transform::WindowsClient));
    bad[12] ^= 0xff;
    ASSERT_TRUE(client.send_raw("127.0.0.1", port, bad));
    wait_until([&] {
        (void)server.receive_frame();
        return errors.size() >= 2u;
    });
    ASSERT_EQ(errors.size(), 2u);
    EXPECT_EQ(errors[1], kMessageErrorInvalid);

    ASSERT_TRUE(server.send_message("127.0.0.1", client.local_port(), 456, {}));
    std::optional<UdpDatagram> reply;
    wait_until([&] {
        reply = client.receive_frame();
        return reply.has_value();
    });
    ASSERT_TRUE(reply);
    EXPECT_EQ(reply->frame.size(), 20u);
    const auto header = decode_header(reply->frame);
    ASSERT_TRUE(header);
    EXPECT_EQ(header->type, 456);
    EXPECT_EQ(server.send_state(), next_state(kUdpDefaultSendState));
}

TEST(SpSocketTransport, UdpSocketReportsNativeBindFailureButNotIdleReads) {
    UdpSocket receiver;
    ASSERT_TRUE(receiver.open(0));
    int error = 0;
    UdpSocket conflicting;
    conflicting.on_socket_error = [&](int code) { error = code; };
    EXPECT_FALSE(conflicting.open(receiver.local_port()));
    EXPECT_FALSE(conflicting.is_open());
    EXPECT_EQ(error, kWsaEaddrinuse);

    receiver.on_socket_error = [&](int code) { error = code; };
    error = 0;
    EXPECT_FALSE(receiver.receive_raw());
    EXPECT_EQ(error, 0);
}

TEST(SpSocketTransport, UdpSocketReturnsEmptyRawDatagrams) {
    UdpSocket receiver;
    UdpSocket sender;
    ASSERT_TRUE(receiver.open(0));
    ASSERT_TRUE(sender.open(0));
    ASSERT_TRUE(sender.send_raw("127.0.0.1", receiver.local_port(), {}));

    std::optional<UdpDatagram> datagram;
    wait_until([&] {
        datagram = receiver.receive_raw();
        return datagram.has_value();
    });
    ASSERT_TRUE(datagram);
    EXPECT_TRUE(datagram->frame.empty());
    EXPECT_EQ(datagram->peer.port, sender.local_port());
    EXPECT_EQ(receiver.recent_received(), datagram->peer);
}

TEST(SpSocketTransport, UdpSocketReceivesMaximumFrameWhenOsAllowsIt) {
    UdpSocket receiver;
    UdpSocket sender;
    TcpSocketOptions options;
    options.send_buffer_bytes = 2 * kMaxFrameSize;
    options.receive_buffer_bytes = 2 * kMaxFrameSize;
    ASSERT_TRUE(receiver.open(0, options));
    ASSERT_TRUE(sender.open(0, options));
    int error = 0;
    sender.on_socket_error = [&](int code) { error = code; };
    const std::vector<std::uint8_t> payload(kMaxFrameSize - kMessageHeaderSize, 0x12);
    const bool sent = sender.send_message("127.0.0.1", receiver.local_port(), 123, payload);
#ifdef __APPLE__
    if (!sent && error == kWsaEmsgsize) {
        GTEST_SKIP() << "Host UDP datagram limit is below the frame size";
    }
#endif
    ASSERT_TRUE(sent) << socket_error_text(error);

    std::optional<UdpDatagram> datagram;
    wait_until([&] {
        datagram = receiver.receive_frame();
        return datagram.has_value();
    });
    ASSERT_TRUE(datagram);
    ASSERT_EQ(datagram->frame.size(), kMaxFrameSize);
    EXPECT_TRUE(std::ranges::equal(std::span(datagram->frame).subspan(kMessageHeaderSize), payload));
}

TEST(SpSocketTransport, TcpServerAcceptsAndExchangesFrames) {
    TcpServer server;
    TcpServerOptions options;
    options.message_limit = 5;
    ASSERT_TRUE(server.open("127.0.0.1", 0, options));
    const auto port = server.local_port();
    ASSERT_NE(port, 0);

    TcpSocket client;
    ASSERT_TRUE(connect_loopback(client, port));

    std::vector<std::uint64_t> accepted;
    std::vector<std::vector<std::uint8_t>> received;
    server.on_accept = [&accepted](std::uintptr_t id, std::string_view) { accepted.push_back(id); };
    server.on_message = [&received](std::uintptr_t, std::span<const std::uint8_t> frame) {
        // Keep an owned copy for assertions after tick() returns.
        received.emplace_back(frame.begin(), frame.end());
    };

    server.tick();
    ASSERT_EQ(accepted.size(), 1u);
    const auto id = accepted.front();

    auto join = plain_frame(20, 17153, 41);
    ASSERT_TRUE(encrypt_frame(join, Transform::WindowsClient));
    ASSERT_TRUE(write_all(client, join));
    wait_until([&] {
        server.tick();
        return !received.empty();
    });
    ASSERT_EQ(received.size(), 1u);
    EXPECT_EQ(received.front().size(), 20u);

    auto* context = server.context(id);
    ASSERT_NE(context, nullptr);
    EXPECT_EQ(context->send_server_state(), kServerSeed);
    EXPECT_EQ(context->receive_server_state(), next_state(41));
    EXPECT_EQ(context->received_message_count(), 1u);
    constexpr std::int32_t custom_state = 77;
    context->set_send_server_state(custom_state);

    auto response = plain_frame(20, 17154, -1);
    ASSERT_TRUE(server.send(id, response));
    std::vector<std::uint8_t> raw;
    wait_until([&] {
        server.tick();
        std::array<std::uint8_t, 64> buffer{};
        const auto [result, count] = client.read(buffer);
        if (result == SocketIo::Progress) {
            raw.insert(raw.end(), buffer.begin(), buffer.begin() + static_cast<std::ptrdiff_t>(count));
        }
        return raw.size() >= 20;
    });
    ASSERT_EQ(raw.size(), 20u);
    const auto header = decrypt_server_frame(raw, Transform::WindowsClient);
    ASSERT_TRUE(header);
    EXPECT_EQ(header->type, 17154);
    EXPECT_EQ(header->state, custom_state);
    ASSERT_NE(server.context(id), nullptr);
    EXPECT_EQ(server.context(id)->send_server_state(), next_state(custom_state));

    TcpSocket replacement;
    ASSERT_TRUE(connect_loopback(replacement, port));
    wait_until([&] {
        server.tick();
        return accepted.size() == 2;
    });
    ASSERT_EQ(accepted.size(), 2u);
    const auto replacement_id = accepted.back();
    client.close();
    ASSERT_TRUE(write_all(replacement, join));
    wait_until([&] {
        server.tick();
        return server.connection_count() == 1 && received.size() == 2;
    });
    EXPECT_EQ(server.connection_count(), 1u);
    EXPECT_EQ(received.size(), 2u);
    EXPECT_EQ(server.context(id), nullptr);
    ASSERT_NE(server.context(replacement_id), nullptr);
    EXPECT_EQ(server.context(replacement_id)->socket(), replacement_id);
}

TEST(SpSocketTransport, TcpServerSeedsAcceptedPeerBeforeIo) {
    TcpServer server;
    TcpServerOptions options;
    options.seed_states_from_socket = true;
    ASSERT_TRUE(server.open("127.0.0.1", 0, options));
    std::optional<std::uintptr_t> accepted;
    server.on_accept = [&](std::uintptr_t id, std::string_view) { accepted = id; };
    TcpSocket client;
    ASSERT_TRUE(connect_loopback(client, server.local_port()));
    wait_until([&] {
        server.tick();
        return accepted.has_value();
    });
    ASSERT_TRUE(accepted);
    const auto* context = server.context(*accepted);
    ASSERT_NE(context, nullptr);
    const auto state = static_cast<std::int32_t>(*accepted);
    EXPECT_EQ(context->send_server_state(), state);
    EXPECT_EQ(context->receive_server_state(), next_state(state));
    ASSERT_TRUE(server.send_message(*accepted, 123, {}));
    ASSERT_NE(server.context(*accepted), nullptr);
    EXPECT_EQ(server.context(*accepted)->send_server_state(), next_state(state));
}

TEST(SpSocketTransport, TcpServerBoundsAcceptsAndServicesExistingPeers) {
    TcpServer server;
    ASSERT_TRUE(server.open("127.0.0.1", 0));
    const auto port = server.local_port();
    ASSERT_NE(port, 0);

    TcpSocket existing;
    ASSERT_TRUE(connect_loopback(existing, port));
    wait_until([&] {
        server.tick();
        return server.connection_count() == 1;
    });
    ASSERT_EQ(server.connection_count(), 1u);

    auto frame = plain_frame(20, 1, 41);
    ASSERT_TRUE(encrypt_frame(frame, Transform::WindowsClient));
    ASSERT_TRUE(write_all(existing, frame));
    std::array<TcpSocket, 65> pending;
    for (auto& socket : pending) ASSERT_TRUE(connect_loopback(socket, port));

    int messages = 0;
    server.on_message = [&](std::uintptr_t, std::span<const std::uint8_t>) { ++messages; };
    server.tick();
    EXPECT_EQ(messages, 1);
    EXPECT_EQ(server.connection_count(), 65u);
    wait_until([&] {
        server.tick();
        return server.connection_count() == 66;
    });
    EXPECT_EQ(server.connection_count(), 66u);
}

TEST(SpSocketTransport, ClientAdoptsFirstServerStateWhenUnseeded) {
    TcpListener listener;
    ASSERT_TRUE(listener.open("127.0.0.1", 0));
    const auto port = listener.local_port();
    ASSERT_NE(port, 0);

    ClientTcpConnection client;
    ASSERT_TRUE(client.open("127.0.0.1", port));
    std::optional<TcpSocket> peer;
    wait_until([&] {
        if (!peer) peer = listener.accept();
        client.tick();
        return peer.has_value() && client.status() == TcpStatus::Connected;
    });
    ASSERT_TRUE(peer);
    ASSERT_EQ(client.status(), TcpStatus::Connected);

    client.set_send_state(kStateUnseeded);
    client.set_receive_state(kStateUnseeded);

    std::vector<std::uint8_t> notified;
    client.on_message = [&](std::span<const std::uint8_t> message) {
        EXPECT_EQ(client.receive_state(), next_state(77));
        notified.assign(message.begin(), message.end());
    };
    auto frame = plain_frame(20, 777, 77);
    ASSERT_TRUE(encrypt_frame(frame, Transform::WindowsClient));
    ASSERT_TRUE(write_all(*peer, frame));
    wait_until([&] {
        client.tick();
        return !notified.empty();
    });
    ASSERT_EQ(notified.size(), 20u);
    const auto received = client.receive();
    ASSERT_TRUE(received);
    EXPECT_EQ(*received, notified);
    EXPECT_EQ(client.receive_state(), next_state(77));
    EXPECT_EQ(client.send_state(), next_state(77));
}

TEST(SpSocketTransport, ServerConnectionQueueCapsAtBufferCapacity) {
    ServerConnection connection;
    auto frame = plain_frame(static_cast<std::int32_t>(ServerConnection::kQueueCapacity), 1, -1);
    EXPECT_TRUE(connection.queue_message(frame));
    EXPECT_EQ(connection.pending_bytes(), ServerConnection::kQueueCapacity);
    EXPECT_FALSE(connection.queue_message(plain_frame(20, 2, -1)));
}
