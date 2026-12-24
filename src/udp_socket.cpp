#include "SPSocket/UdpSocket.hpp"
#include "SPSocket/SocketError.hpp"
#include "socket_size.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstring>
#include <utility>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace sps {
namespace {

static_assert(kUdpReceiveCapacity <= detail::kSocketIntMax);

#ifdef _WIN32
using NativeSocket = SOCKET;
using AddressLength = int;
constexpr NativeSocket kInvalidNativeSocket = INVALID_SOCKET;

int winsock_startup_error() noexcept {
    static const int error = [] {
        WSADATA data{};
        return WSAStartup(MAKEWORD(2, 2), &data);
    }();
    return error;
}

void close_native(NativeSocket sock) noexcept {
    ::closesocket(sock);
}

int recv_native(NativeSocket sock, std::uint8_t* data, int length, sockaddr_in* address,
                AddressLength* address_length) noexcept {
    return ::recvfrom(sock, reinterpret_cast<char*>(data), length, 0,
                      reinterpret_cast<sockaddr*>(address), address_length);
}

int send_native(NativeSocket sock, const std::uint8_t* data, int length,
                const sockaddr_in& address) noexcept {
    return ::sendto(sock, reinterpret_cast<const char*>(data), length, 0,
                    reinterpret_cast<const sockaddr*>(&address), sizeof(address));
}
#else
using NativeSocket = int;
using AddressLength = socklen_t;
constexpr NativeSocket kInvalidNativeSocket = -1;

int winsock_startup_error() noexcept {
    return 0;
}

void close_native(NativeSocket sock) noexcept {
    ::close(sock);
}

int recv_native(NativeSocket sock, std::uint8_t* data, int length, sockaddr_in* address,
                AddressLength* address_length) noexcept {
    return static_cast<int>(::recvfrom(sock, data, static_cast<std::size_t>(length), 0,
                                       reinterpret_cast<sockaddr*>(address), address_length));
}

int send_native(NativeSocket sock, const std::uint8_t* data, int length,
                const sockaddr_in& address) noexcept {
    return static_cast<int>(::sendto(sock, data, static_cast<std::size_t>(length), 0,
                                     reinterpret_cast<const sockaddr*>(&address), sizeof(address)));
}
#endif

bool apply_options(NativeSocket sock, const TcpSocketOptions& options) noexcept {
    const auto set_int = [sock](int name, std::size_t value) {
        if (value == 0) return true;
        const int size = detail::socket_int_size(value);
        return ::setsockopt(sock, SOL_SOCKET, name,
                            reinterpret_cast<const char*>(&size), sizeof(size)) == 0;
    };
    return set_int(SO_SNDBUF, options.send_buffer_bytes) &&
           set_int(SO_RCVBUF, options.receive_buffer_bytes);
}

std::string format_ipv4(const sockaddr_in& address) {
    std::array<char, INET_ADDRSTRLEN> text{};
    if (::inet_ntop(AF_INET, &address.sin_addr, text.data(), text.size()) == nullptr) return {};
    return std::string(text.data());
}

}  // namespace

UdpSocket::~UdpSocket() {
    close();
}

UdpSocket::UdpSocket(UdpSocket&& other) noexcept
    : on_error(std::move(other.on_error)),
      on_socket_error(std::move(other.on_socket_error)),
      handle_(other.handle_),
      bound_port_(other.bound_port_),
      send_state_(other.send_state_),
      receive_state_(other.receive_state_),
      recent_(std::move(other.recent_)),
      accepted_(std::move(other.accepted_)) {
    other.handle_ = kInvalidHandle;
    other.bound_port_ = 0;
}

UdpSocket& UdpSocket::operator=(UdpSocket&& other) noexcept {
    if (this != &other) {
        close();
        handle_ = other.handle_;
        bound_port_ = other.bound_port_;
        send_state_ = other.send_state_;
        receive_state_ = other.receive_state_;
        recent_ = std::move(other.recent_);
        accepted_ = std::move(other.accepted_);
        on_error = std::move(other.on_error);
        on_socket_error = std::move(other.on_socket_error);
        other.handle_ = kInvalidHandle;
        other.bound_port_ = 0;
    }
    return *this;
}

bool UdpSocket::open(std::uint16_t port, const TcpSocketOptions& options) noexcept {
    close();
    if (const int error = winsock_startup_error(); error != 0) return fail_open(error);
    const NativeSocket sock = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock == kInvalidNativeSocket) return fail_open(last_socket_error());
    handle_ = static_cast<std::uintptr_t>(sock);

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(port);
#ifdef _WIN32
    u_long nonblocking = 1;
    if (ioctlsocket(sock, FIONBIO, &nonblocking) != 0) {
#else
    if (::fcntl(sock, F_SETFL, O_NONBLOCK) < 0) {
#endif
        return fail_open(last_socket_error());
    }
    if (!apply_options(sock, options) ||
        ::bind(sock, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) != 0) {
        return fail_open(last_socket_error());
    }
    sockaddr_in bound{};
    AddressLength length = sizeof(bound);
    if (::getsockname(sock, reinterpret_cast<sockaddr*>(&bound), &length) == 0) {
        bound_port_ = ntohs(bound.sin_port);
    } else {
        bound_port_ = port;
    }
    send_state_ = -1;
    receive_state_ = -1;
    recent_ = {};
    accepted_ = {};
    return true;
}

bool UdpSocket::fail_open(int error) noexcept {
    close();
    if (on_socket_error) on_socket_error(error);
    return false;
}

void UdpSocket::report_io_error(int error) noexcept {
    if (error != kWsaEwouldblock && error != kWsaEintr && on_socket_error) {
        on_socket_error(error);
    }
}

void UdpSocket::close() noexcept {
    if (handle_ != kInvalidHandle) {
        close_native(static_cast<NativeSocket>(handle_));
        handle_ = kInvalidHandle;
    }
    bound_port_ = 0;
}

bool UdpSocket::send_raw(std::string_view ipv4, std::uint16_t port,
                         std::span<const std::uint8_t> data) noexcept {
    if (handle_ == kInvalidHandle || ipv4.empty() || ipv4.size() >= INET_ADDRSTRLEN ||
        ipv4.find('\0') != std::string_view::npos || data.size() > kUdpReceiveCapacity) return false;
    std::array<char, INET_ADDRSTRLEN> text{};
    std::ranges::copy(ipv4, text.begin());
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    if (inet_pton(AF_INET, text.data(), &address.sin_addr) != 1) return false;
    const std::uint8_t empty = 0;
    const int result = send_native(static_cast<NativeSocket>(handle_), data.empty() ? &empty : data.data(),
                                    static_cast<int>(data.size()), address);
    if (result < 0) report_io_error(last_socket_error());
    return result >= 0 && static_cast<std::size_t>(result) == data.size();
}

std::optional<UdpDatagram> UdpSocket::receive_raw() noexcept {
    if (handle_ == kInvalidHandle) return std::nullopt;
    std::array<std::uint8_t, kUdpReceiveCapacity> buffer;
    sockaddr_in from{};
    AddressLength from_length = sizeof(from);
    const int count = recv_native(static_cast<NativeSocket>(handle_), buffer.data(),
                                  static_cast<int>(buffer.size()), &from, &from_length);
    if (count < 0) {
        report_io_error(last_socket_error());
        return std::nullopt;
    }
    UdpDatagram out;
    out.peer.ip = format_ipv4(from);
    out.peer.port = ntohs(from.sin_port);
    out.frame.assign(buffer.begin(), buffer.begin() + count);
    recent_ = out.peer;
    return out;
}

bool UdpSocket::send_frame(std::string_view ipv4, std::uint16_t port,
                           std::span<std::uint8_t> frame) noexcept {
    if (!is_valid_size(frame.size())) return false;
    const auto header = decode_header(frame);
    if (!header || header->size != static_cast<std::int32_t>(frame.size())) return false;
    if (send_state_ == kStateUnseeded) send_state_ = kUdpDefaultSendState;

    std::vector<std::uint8_t> wire(frame.begin(), frame.end());
    const auto state_bytes = encode_header(
        MessageHeader{header->size, header->type, header->thirdField, header->checksum, send_state_});
    std::memcpy(wire.data() + offsetof(MessageHeader, state),
                state_bytes.data() + offsetof(MessageHeader, state), sizeof(std::int32_t));
    if (!encrypt_frame(wire, Transform::WindowsClient)) return false;
    send_state_ = next_state(send_state_);
    return send_raw(ipv4, port, wire);
}

bool UdpSocket::send_message(std::string_view ipv4, std::uint16_t port, std::int32_t type,
                             std::span<const std::uint8_t> payload) noexcept {
    if (payload.size() > kMaxFrameSize - kMessageHeaderSize) return false;
    const auto size = kMessageHeaderSize + payload.size();
    if (!is_valid_size(size)) return false;
    std::vector<std::uint8_t> frame(size);
    const auto header = encode_header(
        MessageHeader{static_cast<std::int32_t>(size), type, kThirdField, 0, kStateUnseeded});
    std::copy(header.begin(), header.end(), frame.begin());
    std::copy(payload.begin(), payload.end(), frame.begin() + static_cast<std::ptrdiff_t>(kMessageHeaderSize));
    return send_frame(ipv4, port, frame);
}

std::optional<UdpDatagram> UdpSocket::receive_frame() noexcept {
    auto datagram = receive_raw();
    if (!datagram) return std::nullopt;
    if (!is_valid_size(datagram->frame.size())) {
        if (on_error) on_error(kMessageErrorInvalid);
        return std::nullopt;
    }
    Transform detected = Transform::Legacy;
    std::vector<std::uint8_t> plain = datagram->frame;
    const auto header = detect_and_decrypt_client_frame(plain, &detected);
    if (!header) {
        if (on_error) on_error(kMessageErrorInvalid);
        return std::nullopt;
    }
    if (header->state == receive_state_ && datagram->peer == accepted_) {
        if (on_error) on_error(kMessageErrorState);
        return std::nullopt;
    }
    // Raw receive already recorded the source; only valid frames update this pair.
    accepted_ = datagram->peer;
    receive_state_ = header->state;
    return UdpDatagram{datagram->peer, std::move(plain)};
}

std::string UdpSocket::local_ipv4() {
    if (winsock_startup_error() != 0) return "127.0.0.1";
    std::array<char, 256> host{};
    if (::gethostname(host.data(), static_cast<int>(host.size())) != 0) return "127.0.0.1";
    host.back() = '\0';
    const hostent* entry = ::gethostbyname(host.data());
    if (entry == nullptr || entry->h_addr_list == nullptr || entry->h_addr_list[0] == nullptr) {
        return "127.0.0.1";
    }
    std::array<char, INET_ADDRSTRLEN> text{};
    if (::inet_ntop(AF_INET, entry->h_addr_list[0], text.data(), text.size()) == nullptr) {
        return "127.0.0.1";
    }
    return std::string(text.data());
}

}  // namespace sps
