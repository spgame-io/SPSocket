#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <string_view>
#include <vector>

#include "SPSocket/Codec.hpp"
#include "SPSocket/ServerConnection.hpp"
#include "SPSocket/TcpSocket.hpp"

#ifndef _WIN32
#include <arpa/inet.h>
#include <fcntl.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace {

using Clock = std::chrono::steady_clock;

std::vector<std::uint8_t> make_frame(std::size_t size, std::int32_t type, std::int32_t state) {
    std::vector<std::uint8_t> frame(size, 0);
    const auto header = sps::encode_header(sps::MessageHeader{static_cast<std::int32_t>(size), type,
                                                              sps::kThirdField, 0, state});
    std::copy(header.begin(), header.end(), frame.begin());
    for (std::size_t i = sps::kMessageHeaderSize; i < size; ++i) {
        frame[i] = static_cast<std::uint8_t>((i * 37u + 11u) & 0xffu);
    }
    return frame;
}

// Time the input copy, encoding, and decoding together. Count frame bytes once
// per iteration, not once per pass through the codec.
void bench_codec(std::size_t size, std::size_t iterations) {
    const auto plain = make_frame(size, 10517, 41);
    std::array<std::uint8_t, sps::kMaxFrameSize> buffer{};
    volatile std::uint32_t sink = 0;
    const auto start = Clock::now();
    for (std::size_t i = 0; i < iterations; ++i) {
        std::memcpy(buffer.data(), plain.data(), size);
        auto view = std::span(buffer).first(size);
        if (!sps::encrypt_frame(view, sps::Transform::WindowsClient)) return;
        const auto header = sps::decrypt_frame(view, sps::Transform::WindowsClient);
        if (!header) return;
        sink ^= static_cast<std::uint32_t>(header->checksum);
    }
    const auto elapsed = std::chrono::duration<double>(Clock::now() - start).count();
    const auto bytes = static_cast<double>(size) * static_cast<double>(iterations);
    std::cout << "codec.windows." << size << "B  " << (bytes / elapsed / 1e6) << " MB/s\n";
}

// Time feeding and draining one complete frame per iteration, without socket
// I/O. Fixture encoding happens before the timer starts.
void bench_server_connection(std::size_t size, std::size_t iterations) {
    const auto plain = make_frame(size, 17153, 41);
    auto wire = plain;
    if (!sps::encrypt_frame(wire, sps::Transform::WindowsClient)) return;
    sps::ServerConnection connection;
    const auto start = Clock::now();
    for (std::size_t i = 0; i < iterations; ++i) {
        if (!connection.feed(wire)) return;
        if (!connection.has_frame()) return;
        auto frame = connection.pop_frame();
        if (frame.size() != size) return;
    }
    const auto elapsed = std::chrono::duration<double>(Clock::now() - start).count();
    const auto bytes = static_cast<double>(size) * static_cast<double>(iterations);
    std::cout << "connection.feed." << size << "B  " << (bytes / elapsed / 1e6) << " MB/s\n";
}

#ifndef _WIN32
bool poll_ready(int fd, short events) {
    pollfd item{fd, events, 0};
    return ::poll(&item, 1, 1000) > 0 && (item.revents & events) != 0;
}

bool write_all(sps::TcpSocket& socket, std::span<const std::uint8_t> bytes) {
    while (!bytes.empty()) {
        const auto result = socket.write(bytes);
        if (result.status == sps::SocketIo::Retry) continue;
        if (result.status != sps::SocketIo::Progress) return false;
        bytes = bytes.subspan(result.bytes);
    }
    return true;
}

bool read_all(sps::TcpSocket& socket, std::span<std::uint8_t> bytes) {
    while (!bytes.empty()) {
        const auto result = socket.read(bytes);
        if (result.status == sps::SocketIo::Retry) continue;
        if (result.status != sps::SocketIo::Progress) return false;
        bytes = bytes.subspan(result.bytes);
    }
    return true;
}

bool raw_send(int fd, std::span<const std::uint8_t> bytes) {
    while (!bytes.empty()) {
        const auto count = ::send(fd, bytes.data(), bytes.size(), 0);
        if (count <= 0) return false;
        bytes = bytes.subspan(static_cast<std::size_t>(count));
    }
    return true;
}

bool raw_recv(int fd, std::span<std::uint8_t> bytes) {
    while (!bytes.empty()) {
        const auto count = ::recv(fd, bytes.data(), bytes.size(), 0);
        if (count <= 0) return false;
        bytes = bytes.subspan(static_cast<std::size_t>(count));
    }
    return true;
}

void bench_loopback() {
    const int listener = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener < 0) return;
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = 0;
    if (::bind(listener, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) != 0 ||
        ::listen(listener, 1) != 0) {
        ::close(listener);
        return;
    }
    socklen_t length = sizeof(address);
    if (::getsockname(listener, reinterpret_cast<sockaddr*>(&address), &length) != 0) {
        ::close(listener);
        return;
    }

    sps::TcpSocket socket;
    const auto port = ntohs(address.sin_port);
    if (socket.open("127.0.0.1", port) == sps::SocketConnect::Failed) {
        ::close(listener);
        return;
    }
    while (socket.poll_connect() == sps::SocketConnect::Pending) {}
    if (!poll_ready(listener, POLLIN)) {
        ::close(listener);
        return;
    }
    const int peer = ::accept(listener, nullptr, nullptr);
    ::close(listener);
    if (peer < 0) return;

    // Transfer one chunk at a time on the same thread; connection setup is untimed.
    constexpr std::size_t kChunk = 1024;
    constexpr std::size_t kChunks = 1024;
    std::array<std::uint8_t, kChunk> chunk{};
    chunk.fill(0x5a);
    const auto start = Clock::now();
    for (std::size_t i = 0; i < kChunks; ++i) {
        if (!write_all(socket, chunk)) break;
        if (!raw_recv(peer, chunk)) break;
    }
    const auto elapsed = std::chrono::duration<double>(Clock::now() - start).count();
    std::cout << "socket.loopback.stream  " << (static_cast<double>(kChunk) * kChunks / elapsed / 1e6)
              << " MB/s\n";

    // Ping-pong measures both directions in microseconds per round trip.
    std::array<std::uint8_t, 64> ping{};
    ping.fill(0x33);
    constexpr std::size_t kPings = 10000;
    const auto latency_start = Clock::now();
    for (std::size_t i = 0; i < kPings; ++i) {
        if (!write_all(socket, ping)) break;
        if (!raw_recv(peer, ping)) break;
        if (!raw_send(peer, ping)) break;
        if (!read_all(socket, ping)) break;
    }
    const auto latency = std::chrono::duration<double, std::micro>(Clock::now() - latency_start).count() /
                         static_cast<double>(kPings);
    std::cout << "socket.loopback.pingpong  " << latency << " us\n";
    ::close(peer);
}
#endif

}  // namespace

int main() {
    constexpr std::size_t kSmallIterations = 200000;
    for (const auto size : {std::size_t{64}, std::size_t{512}, std::size_t{4096}, std::size_t{16384}}) {
        bench_codec(size, size < 4096 ? kSmallIterations : 20000);
        bench_server_connection(size, size < 4096 ? kSmallIterations : 20000);
    }
#ifndef _WIN32
    bench_loopback();
#endif
    return 0;
}
