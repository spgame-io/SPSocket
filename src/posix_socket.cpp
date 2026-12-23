#include "SPSocket/TcpSocket.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <utility>

#include <arpa/inet.h>
#include <fcntl.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

namespace sps {
namespace {

#ifdef SO_NOSIGPIPE
constexpr int kSendFlags = 0;
#else
constexpr int kSendFlags = MSG_NOSIGNAL;
#endif

int fd(std::uintptr_t handle) noexcept {
    return static_cast<int>(handle);
}

SocketIoResult io_result(ssize_t count) noexcept {
    if (count > 0) return {SocketIo::Progress, static_cast<std::size_t>(count)};
    if (count == 0) return {SocketIo::Closed, 0};
    if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) return {SocketIo::Retry, 0};
    return {SocketIo::Failed, 0};
}

}  // namespace

TcpSocket::~TcpSocket() {
    close();
}

SocketConnect TcpSocket::open(std::string_view ipv4, std::uint16_t port) noexcept {
    close();
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    std::array<char, INET_ADDRSTRLEN> text{};
    if (port == 0 || ipv4.empty() || ipv4.size() >= text.size() ||
        ipv4.find('\0') != std::string_view::npos) {
        return SocketConnect::Failed;
    }
    std::ranges::copy(ipv4, text.begin());
    if (inet_pton(AF_INET, text.data(), &address.sin_addr) != 1) return SocketConnect::Failed;

    const auto sock = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock < 0) return SocketConnect::Failed;
    handle_ = static_cast<std::uintptr_t>(sock);
    if (fcntl(sock, F_SETFD, FD_CLOEXEC) < 0 || fcntl(sock, F_SETFL, O_NONBLOCK) < 0) {
        close();
        return SocketConnect::Failed;
    }
#ifdef SO_NOSIGPIPE
    const int enabled = 1;
    if (setsockopt(sock, SOL_SOCKET, SO_NOSIGPIPE, &enabled, sizeof(enabled)) < 0) {
        close();
        return SocketConnect::Failed;
    }
#endif
    if (::connect(sock, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) == 0) {
        return SocketConnect::Connected;
    }
    if (errno == EINPROGRESS || errno == EINTR) return SocketConnect::Pending;
    close();
    return SocketConnect::Failed;
}

SocketConnect TcpSocket::poll_connect() noexcept {
    if (handle_ == kInvalidHandle) return SocketConnect::Failed;
    pollfd ready{fd(handle_), POLLOUT, 0};
    const auto result = ::poll(&ready, 1, 0);
    if (result == 0 || (result < 0 && errno == EINTR)) return SocketConnect::Pending;
    int error = 0;
    socklen_t size = sizeof(error);
    if (result < 0 || (ready.revents & POLLNVAL) != 0 ||
        getsockopt(fd(handle_), SOL_SOCKET, SO_ERROR, &error, &size) < 0 || error != 0 ||
        (ready.revents & POLLOUT) == 0) {
        close();
        return SocketConnect::Failed;
    }
    return SocketConnect::Connected;
}

void TcpSocket::close() noexcept {
    if (handle_ != kInvalidHandle) {
        ::close(std::exchange(handle_, kInvalidHandle));
    }
}

SocketIoResult TcpSocket::read(std::span<std::uint8_t> out) noexcept {
    if (handle_ == kInvalidHandle) return {SocketIo::Failed, 0};
    return io_result(::recv(fd(handle_), out.data(), out.size(), 0));
}

SocketIoResult TcpSocket::write(std::span<const std::uint8_t> data) noexcept {
    if (handle_ == kInvalidHandle) return {SocketIo::Failed, 0};
    return io_result(::send(fd(handle_), data.data(), data.size(), kSendFlags));
}

}  // namespace sps
