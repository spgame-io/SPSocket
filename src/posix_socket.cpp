#include "SPSocket/TcpSocket.hpp"
#include "socket_size.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <utility>

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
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

bool apply_socket_options(int sock, const TcpSocketOptions& options) noexcept {
    const auto set_int = [sock](int name, std::size_t value) {
        if (value == 0) return true;
        const int size = detail::socket_int_size(value);
        return setsockopt(sock, SOL_SOCKET, name, &size, sizeof(size)) == 0;
    };
    if (!set_int(SO_SNDBUF, options.send_buffer_bytes)) return false;
    if (!set_int(SO_RCVBUF, options.receive_buffer_bytes)) return false;
    return true;
}

bool configure_nonblocking(int sock) noexcept {
    if (fcntl(sock, F_SETFD, FD_CLOEXEC) < 0) return false;
    if (fcntl(sock, F_SETFL, O_NONBLOCK) < 0) return false;
#ifdef SO_NOSIGPIPE
    const int enabled = 1;
    if (setsockopt(sock, SOL_SOCKET, SO_NOSIGPIPE, &enabled, sizeof(enabled)) < 0) return false;
#endif
    return true;
}

}  // namespace

TcpSocket::~TcpSocket() {
    close();
}

SocketConnect TcpSocket::open(std::string_view ipv4, std::uint16_t port,
                              const TcpSocketOptions& options) noexcept {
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
    // Take ownership before configuration so failure paths can use close().
    handle_ = static_cast<std::uintptr_t>(sock);
    if (!configure_nonblocking(sock) || !apply_socket_options(sock, options)) {
        close();
        return SocketConnect::Failed;
    }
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
    // Writability can also signal a failed connect; check the socket result.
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


std::string TcpSocket::peer_ipv4() const noexcept {
    if (handle_ == kInvalidHandle) return {};
    sockaddr_in address{};
    socklen_t length = sizeof(address);
    if (getpeername(fd(handle_), reinterpret_cast<sockaddr*>(&address), &length) < 0) return {};
    std::array<char, INET_ADDRSTRLEN> text{};
    if (inet_ntop(AF_INET, &address.sin_addr, text.data(), text.size()) == nullptr) return {};
    return std::string(text.data());
}

std::uint16_t TcpSocket::peer_port() const noexcept {
    if (handle_ == kInvalidHandle) return 0;
    sockaddr_in address{};
    socklen_t length = sizeof(address);
    if (getpeername(fd(handle_), reinterpret_cast<sockaddr*>(&address), &length) < 0) return 0;
    return ntohs(address.sin_port);
}

void TcpSocket::close() noexcept {
    if (handle_ != kInvalidHandle) {
        ::close(fd(std::exchange(handle_, kInvalidHandle)));
    }
}

SocketIoResult TcpSocket::read(std::span<std::uint8_t> out) noexcept {
    if (handle_ == kInvalidHandle) return {SocketIo::Failed, 0};
    const auto length = static_cast<std::size_t>(detail::socket_int_size(out.size()));
    return io_result(::recv(fd(handle_), out.data(), length, 0));
}

SocketIoResult TcpSocket::write(std::span<const std::uint8_t> data) noexcept {
    if (handle_ == kInvalidHandle) return {SocketIo::Failed, 0};
    const auto length = static_cast<std::size_t>(detail::socket_int_size(data.size()));
    return io_result(::send(fd(handle_), data.data(), length, kSendFlags));
}

TcpListener::~TcpListener() {
    close();
}

bool TcpListener::open(std::string_view ipv4, std::uint16_t port, int backlog,
                       const TcpSocketOptions& options) noexcept {
    close();
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    if (ipv4.empty()) {
        address.sin_addr.s_addr = htonl(INADDR_ANY);
    } else {
        std::array<char, INET_ADDRSTRLEN> text{};
        if (ipv4.size() >= text.size() || ipv4.find('\0') != std::string_view::npos) return false;
        std::ranges::copy(ipv4, text.begin());
        if (inet_pton(AF_INET, text.data(), &address.sin_addr) != 1) return false;
    }

    const auto sock = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock < 0) return false;
    handle_ = static_cast<std::uintptr_t>(sock);
    const int reuse = 1;
    if (setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) < 0 ||
        !configure_nonblocking(sock) || !apply_socket_options(sock, options) ||
        ::bind(sock, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) < 0 ||
        ::listen(sock, backlog > 0 ? backlog : 200) < 0) {
        close();
        return false;
    }
    return true;
}

std::optional<TcpSocket> TcpListener::accept() noexcept {
    if (handle_ == kInvalidHandle) return std::nullopt;
    int client = -1;
    do {
        client = ::accept(fd(handle_), nullptr, nullptr);
    } while (client < 0 && errno == EINTR);
    if (client < 0) return std::nullopt;
    if (!configure_nonblocking(client)) {
        ::close(client);
        return std::nullopt;
    }
    return TcpSocket(static_cast<std::uintptr_t>(client));
}

void TcpListener::close() noexcept {
    if (handle_ != kInvalidHandle) {
        ::close(fd(std::exchange(handle_, kInvalidHandle)));
    }
}

std::uint16_t TcpListener::local_port() const noexcept {
    if (handle_ == kInvalidHandle) return 0;
    sockaddr_in address{};
    socklen_t length = sizeof(address);
    if (getsockname(fd(handle_), reinterpret_cast<sockaddr*>(&address), &length) < 0) return 0;
    return ntohs(address.sin_port);
}

}  // namespace sps
