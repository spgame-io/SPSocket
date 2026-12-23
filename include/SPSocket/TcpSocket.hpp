#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace sps {

enum class SocketConnect { Connected, Pending, Failed };
enum class SocketIo { Progress, Retry, Closed, Failed };

struct SocketIoResult {
    SocketIo status;
    std::size_t bytes;
};

/// Owns one nonblocking IPv4 TCP stream. No DNS, buffering or deadlines.
class TcpSocket {
public:
    TcpSocket() = default;
    ~TcpSocket();
    TcpSocket(const TcpSocket&) = delete;
    TcpSocket& operator=(const TcpSocket&) = delete;

    [[nodiscard]] SocketConnect open(std::string_view ipv4, std::uint16_t port) noexcept;
    [[nodiscard]] SocketConnect poll_connect() noexcept;
    void close() noexcept;

    [[nodiscard]] SocketIoResult read(std::span<std::uint8_t> out) noexcept;
    [[nodiscard]] SocketIoResult write(std::span<const std::uint8_t> data) noexcept;

private:
    static constexpr std::uintptr_t kInvalidHandle = static_cast<std::uintptr_t>(-1);
    std::uintptr_t handle_ = kInvalidHandle;
};

}  // namespace sps
