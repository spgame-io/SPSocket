#include "SPSocket/TcpSocket.hpp"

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

bool ensure_winsock() noexcept {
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

}  // namespace

TcpSocket::~TcpSocket() {
    close();
}

SocketConnect TcpSocket::open(std::string_view ipv4, std::uint16_t port) noexcept {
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
    u_long nonblocking = 1;
    if (ioctlsocket(sock, FIONBIO, &nonblocking) != 0) {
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
    int error = 0;
    int size = sizeof(error);
    if (getsockopt(sock, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&error), &size) != 0 || error != 0) {
        close();
        return SocketConnect::Failed;
    }
    return SocketConnect::Connected;
}

void TcpSocket::close() noexcept {
    if (handle_ != kInvalidHandle) {
        ::closesocket(static_cast<SOCKET>(std::exchange(handle_, kInvalidHandle)));
    }
}

SocketIoResult TcpSocket::read(std::span<std::uint8_t> out) noexcept {
    if (handle_ == kInvalidHandle) return {SocketIo::Failed, 0};
    return io_result(::recv(static_cast<SOCKET>(handle_), reinterpret_cast<char*>(out.data()),
                            static_cast<int>(out.size()), 0));
}

SocketIoResult TcpSocket::write(std::span<const std::uint8_t> data) noexcept {
    if (handle_ == kInvalidHandle) return {SocketIo::Failed, 0};
    return io_result(::send(static_cast<SOCKET>(handle_), reinterpret_cast<const char*>(data.data()),
                            static_cast<int>(data.size()), 0));
}

}  // namespace sps
