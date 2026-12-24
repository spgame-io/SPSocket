#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace sps {

enum class SocketConnect { Connected, Pending, Failed };
/// `Progress` transfers bytes; `Retry` can be tried again later. `Closed` is
/// a zero-byte native I/O result (peer EOF for a nonempty read). `Failed`
/// reports an I/O error or an invalid handle. I/O calls do not close the socket.
enum class SocketIo { Progress, Retry, Closed, Failed };

struct SocketIoResult {
    SocketIo status;
    std::size_t bytes;  ///< Bytes actually transferred; zero unless `Progress`.
};

/// Requested OS socket buffer sizes in bytes, not frame or queue limits.
/// Zero leaves that option unchanged; the OS determines the effective size.
struct TcpSocketOptions {
    std::size_t send_buffer_bytes = 0x20000;
    std::size_t receive_buffer_bytes = 0x20000;
};

/// Owns one nonblocking IPv4 TCP stream. Moving transfers the handle; closing
/// or destroying the owner releases it. No DNS lookup, library-managed
/// buffering, or deadlines.
class TcpSocket {
public:
    TcpSocket() = default;
    ~TcpSocket();
    TcpSocket(const TcpSocket&) = delete;
    TcpSocket& operator=(const TcpSocket&) = delete;
    TcpSocket(TcpSocket&& other) noexcept : handle_(other.handle_) {
        other.handle_ = kInvalidHandle;
    }
    TcpSocket& operator=(TcpSocket&& other) noexcept {
        if (this != &other) {
            close();
            handle_ = other.handle_;
            other.handle_ = kInvalidHandle;
        }
        return *this;
    }

    /// Replaces any current stream and starts a connection to numeric IPv4
    /// text and a nonzero port in host byte order. A failed open leaves no handle.
    [[nodiscard]] SocketConnect open(std::string_view ipv4, std::uint16_t port) noexcept {
        return open(ipv4, port, TcpSocketOptions{});
    }
    [[nodiscard]] SocketConnect open(std::string_view ipv4, std::uint16_t port,
                                     const TcpSocketOptions& options) noexcept;
    /// After `Pending`, checks for completion without waiting. `Failed` leaves
    /// the socket closed; the caller decides when to stop polling.
    [[nodiscard]] SocketConnect poll_connect() noexcept;
    void close() noexcept;

    /// Attempts one I/O operation on at most `INT_MAX` bytes of the span, and
    /// may transfer a shorter prefix. Use nonempty spans to distinguish EOF
    /// on read from a zero-length request.
    [[nodiscard]] SocketIoResult read(std::span<std::uint8_t> out) noexcept;
    [[nodiscard]] SocketIoResult write(std::span<const std::uint8_t> data) noexcept;

    /// Borrowed platform handle, or `std::uintptr_t(-1)` when closed. Do not
    /// close the handle directly. `is_open()` does not imply connected or live.
    [[nodiscard]] std::uintptr_t native_handle() const noexcept { return handle_; }
    [[nodiscard]] bool is_open() const noexcept { return handle_ != kInvalidHandle; }
    /// Peer address text, or an empty string if unavailable.
    [[nodiscard]] std::string peer_ipv4() const noexcept;
    /// Peer port in host byte order, or zero if unavailable.
    [[nodiscard]] std::uint16_t peer_port() const noexcept;

private:
    friend class TcpListener;
    explicit TcpSocket(std::uintptr_t handle) noexcept : handle_(handle) {}

    static constexpr std::uintptr_t kInvalidHandle = static_cast<std::uintptr_t>(-1);
    std::uintptr_t handle_ = kInvalidHandle;
};

/// Owns a nonblocking IPv4 listening socket, independent of accepted sockets.
class TcpListener {
public:
    TcpListener() = default;
    ~TcpListener();
    TcpListener(const TcpListener&) = delete;
    TcpListener& operator=(const TcpListener&) = delete;

    /// Replaces any existing listener. An omitted or empty address binds all
    /// IPv4 interfaces. Port zero requests an OS-assigned port; nonpositive
    /// `backlog` uses the default. `options` are applied to the listener.
    [[nodiscard]] bool open(std::uint16_t port, int backlog = 200) noexcept {
        return open("0.0.0.0", port, backlog, TcpSocketOptions{});
    }
    [[nodiscard]] bool open(std::string_view ipv4, std::uint16_t port, int backlog = 200,
                            const TcpSocketOptions& options = {}) noexcept;
    /// Transfers ownership of one connected, nonblocking stream to the caller.
    /// Returns `nullopt` when no stream can be accepted, including on error.
    [[nodiscard]] std::optional<TcpSocket> accept() noexcept;
    /// Releases the listener without closing previously accepted streams.
    void close() noexcept;

    [[nodiscard]] bool is_open() const noexcept { return handle_ != kInvalidHandle; }
    /// Borrowed platform handle, or `std::uintptr_t(-1)` when closed.
    [[nodiscard]] std::uintptr_t native_handle() const noexcept { return handle_; }
    /// Bound port in host byte order, or zero if unavailable.
    [[nodiscard]] std::uint16_t local_port() const noexcept;

private:
    static constexpr std::uintptr_t kInvalidHandle = static_cast<std::uintptr_t>(-1);
    std::uintptr_t handle_ = kInvalidHandle;
};

}  // namespace sps
