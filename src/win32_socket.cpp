#include "SPSocket/TcpSocket.hpp"
#include "socket_size.hpp"

#include <algorithm>
#include <array>
#include <utility>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>

namespace sps {
namespace {

static_assert(sizeof(SOCKET) == sizeof(std::uintptr_t));
static_assert(static_cast<std::uintptr_t>(INVALID_SOCKET) == static_cast<std::uintptr_t>(-1));

bool ensure_winsock() noexcept {
    // TCP opens initialize Winsock independently of the explicit runtime helpers.
    static bool started = [] {
        WSADATA data{};
        return WSAStartup(MAKEWORD(2, 2), &data) == 0;
    }();
    return started;
}

SocketIoResult io_result(int result) noexcept {
    if (result > 0) return {SocketIo::Progress, static_cast<std::size_t>(result)};
    if (result == 0) return {SocketIo::Closed, 0};
    const auto error = WSAGetLastError();
    if (error == WSAEWOULDBLOCK || error == WSAEINTR || error == WSAEINPROGRESS) {
        return {SocketIo::Retry, 0};
    }
    return {SocketIo::Failed, 0};
}

bool apply_socket_options(SOCKET sock, const TcpSocketOptions& options) noexcept {
    const auto set_int = [sock](int name, std::size_t value) {
        if (value == 0) return true;
        const int size = detail::socket_int_size(value);
        return setsockopt(sock, SOL_SOCKET, name, reinterpret_cast<const char*>(&size),
                          sizeof(size)) == 0;
    };
    if (!set_int(SO_SNDBUF, options.send_buffer_bytes)) return false;
    if (!set_int(SO_RCVBUF, options.receive_buffer_bytes)) return false;
    return true;
}

bool configure_nonblocking(SOCKET sock) noexcept {
    u_long nonblocking = 1;
    return ioctlsocket(sock, FIONBIO, &nonblocking) == 0;
}

}  // namespace

TcpSocket::~TcpSocket() {
    close();
}

SocketConnect TcpSocket::open(std::string_view ipv4, std::uint16_t port,
                              const TcpSocketOptions& options) noexcept {
    close();
    if (!ensure_winsock() || port == 0 || ipv4.empty() || ipv4.size() >= INET_ADDRSTRLEN ||
        ipv4.find('\0') != std::string_view::npos) {
        return SocketConnect::Failed;
    }
    std::array<char, INET_ADDRSTRLEN> text{};
    std::ranges::copy(ipv4, text.begin());
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    if (inet_pton(AF_INET, text.data(), &address.sin_addr) != 1) return SocketConnect::Failed;

    const SOCKET sock = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock == INVALID_SOCKET) return SocketConnect::Failed;
    handle_ = static_cast<std::uintptr_t>(sock);
    if (!configure_nonblocking(sock) || !apply_socket_options(sock, options)) {
        close();
        return SocketConnect::Failed;
    }
    if (::connect(sock, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) == 0) {
        return SocketConnect::Connected;
    }
    const auto error = WSAGetLastError();
    if (error == WSAEWOULDBLOCK || error == WSAEINPROGRESS || error == WSAEINTR) {
        return SocketConnect::Pending;
    }
    close();
    return SocketConnect::Failed;
}

SocketConnect TcpSocket::poll_connect() noexcept {
    if (handle_ == kInvalidHandle) return SocketConnect::Failed;
    const auto sock = static_cast<SOCKET>(handle_);
    fd_set writable{};
    fd_set failed{};
    FD_ZERO(&writable);
    FD_ZERO(&failed);
    FD_SET(sock, &writable);
    FD_SET(sock, &failed);
    timeval timeout{};
    const int result = ::select(0, nullptr, &writable, &failed, &timeout);
    if (result == 0 || (result == SOCKET_ERROR && WSAGetLastError() == WSAEINTR)) {
        return SocketConnect::Pending;
    }
    if (result == SOCKET_ERROR || FD_ISSET(sock, &failed) || !FD_ISSET(sock, &writable)) {
        close();
        return SocketConnect::Failed;
    }
    // Read the connect result from the socket before reporting success.
    int error = 0;
    int size = sizeof(error);
    if (getsockopt(sock, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&error), &size) != 0 || error != 0) {
        close();
        return SocketConnect::Failed;
    }
    return SocketConnect::Connected;
}


std::string TcpSocket::peer_ipv4() const noexcept {
    if (handle_ == kInvalidHandle) return {};
    sockaddr_in address{};
    int length = sizeof(address);
    if (getpeername(static_cast<SOCKET>(handle_), reinterpret_cast<sockaddr*>(&address), &length) != 0) {
        return {};
    }
    std::array<char, INET_ADDRSTRLEN> text{};
    if (inet_ntop(AF_INET, &address.sin_addr, text.data(), text.size()) == nullptr) return {};
    return std::string(text.data());
}

std::uint16_t TcpSocket::peer_port() const noexcept {
    if (handle_ == kInvalidHandle) return 0;
    sockaddr_in address{};
    int length = sizeof(address);
    if (getpeername(static_cast<SOCKET>(handle_), reinterpret_cast<sockaddr*>(&address), &length) != 0) {
        return 0;
    }
    return ntohs(address.sin_port);
}

void TcpSocket::close() noexcept {
    if (handle_ != kInvalidHandle) {
        ::closesocket(static_cast<SOCKET>(std::exchange(handle_, kInvalidHandle)));
    }
}

SocketIoResult TcpSocket::read(std::span<std::uint8_t> out) noexcept {
    if (handle_ == kInvalidHandle) return {SocketIo::Failed, 0};
    return io_result(::recv(static_cast<SOCKET>(handle_), reinterpret_cast<char*>(out.data()),
                            detail::socket_int_size(out.size()), 0));
}

SocketIoResult TcpSocket::write(std::span<const std::uint8_t> data) noexcept {
    if (handle_ == kInvalidHandle) return {SocketIo::Failed, 0};
    return io_result(::send(static_cast<SOCKET>(handle_), reinterpret_cast<const char*>(data.data()),
                            detail::socket_int_size(data.size()), 0));
}

TcpListener::~TcpListener() {
    close();
}

bool TcpListener::open(std::string_view ipv4, std::uint16_t port, int backlog,
                       const TcpSocketOptions& options) noexcept {
    close();
    if (!ensure_winsock()) return false;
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

    const SOCKET sock = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock == INVALID_SOCKET) return false;
    handle_ = static_cast<std::uintptr_t>(sock);
    const int exclusive = 1;
    if (setsockopt(sock, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<const char*>(&exclusive),
                   sizeof(exclusive)) != 0 ||
        !configure_nonblocking(sock) || !apply_socket_options(sock, options) ||
        ::bind(sock, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) == SOCKET_ERROR ||
        ::listen(sock, backlog > 0 ? backlog : 200) == SOCKET_ERROR) {
        close();
        return false;
    }
    return true;
}

std::optional<TcpSocket> TcpListener::accept() noexcept {
    if (handle_ == kInvalidHandle) return std::nullopt;
    SOCKET client = INVALID_SOCKET;
    do {
        client = ::accept(static_cast<SOCKET>(handle_), nullptr, nullptr);
    } while (client == INVALID_SOCKET && WSAGetLastError() == WSAEINTR);
    if (client == INVALID_SOCKET) return std::nullopt;
    if (!configure_nonblocking(client)) {
        ::closesocket(client);
        return std::nullopt;
    }
    return TcpSocket(static_cast<std::uintptr_t>(client));
}

void TcpListener::close() noexcept {
    if (handle_ != kInvalidHandle) {
        ::closesocket(static_cast<SOCKET>(std::exchange(handle_, kInvalidHandle)));
    }
}

std::uint16_t TcpListener::local_port() const noexcept {
    if (handle_ == kInvalidHandle) return 0;
    sockaddr_in address{};
    int length = sizeof(address);
    if (getsockname(static_cast<SOCKET>(handle_), reinterpret_cast<sockaddr*>(&address), &length) != 0) {
        return 0;
    }
    return ntohs(address.sin_port);
}

}  // namespace sps
