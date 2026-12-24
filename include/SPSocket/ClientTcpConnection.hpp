#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "SPSocket/Codec.hpp"
#include "SPSocket/TcpSocket.hpp"

namespace sps {

enum class TcpStatus { Closed, Connecting, Connected, Failed };

/// Single-threaded client that owns its TCP stream and frame queues. Call
/// `tick()` from your event loop; the connection has no worker or deadline.
class ClientTcpConnection {
public:
    ClientTcpConnection() = default;
    ~ClientTcpConnection();
    ClientTcpConnection(const ClientTcpConnection&) = delete;
    ClientTcpConnection& operator=(const ClientTcpConnection&) = delete;

    /// Discards the previous connection and starts a new one using numeric
    /// IPv4 text and a nonzero port in host byte order. True means connected
    /// or still connecting; false means the attempt failed.
    [[nodiscard]] bool open(std::string_view ipv4, std::uint16_t port) {
        return open(ipv4, port, TcpSocketOptions{});
    }
    [[nodiscard]] bool open(std::string_view ipv4, std::uint16_t port,
                            const TcpSocketOptions& options);
    /// Closes without flushing or firing a callback. Drops both queues and
    /// restores `kClientSeed` for sends and `kServerSeed` for receives.
    /// Callbacks stay installed.
    void close() noexcept;
    /// Reports `Connected` after failure while received frames remain queued.
    /// Use `is_connect()` to check the connection state without this override.
    [[nodiscard]] TcpStatus status() const noexcept;
    /// Polls a pending connection, then services reads and writes while connected.
    void tick();

    /// Copies a payload into the outbound queue; no I/O happens here. Requires
    /// a connected stream, a positive type, and a payload length divisible by
    /// four (zero is allowed). Returns false if invalid or over the queue limits
    /// (32 frames and 16 KiB including headers). True does not mean delivered.
    [[nodiscard]] bool send(std::int32_t type, std::span<const std::uint8_t> payload);
    /// Transfers the oldest queued plaintext frame (including its header), or
    /// returns `nullopt` if empty. Drain this queue even when using `on_message`:
    /// `tick()` pauses reading while 32 frames remain queued.
    [[nodiscard]] std::optional<std::vector<std::uint8_t>> receive();

    /// Borrowed handle with the same lifetime rules as `TcpSocket::native_handle()`.
    [[nodiscard]] std::uintptr_t native_handle() const noexcept {
        return socket_.native_handle();
    }
    [[nodiscard]] bool is_connect() const noexcept { return status_ == TcpStatus::Connected; }

    /// Send state used for a new outgoing frame. Advances when that frame first
    /// makes write progress.
    [[nodiscard]] std::int32_t send_state() const noexcept { return tx_state_; }
    /// Expected state of the next inbound frame. If unseeded, takes the first
    /// accepted frame's state as the starting point before advancing.
    [[nodiscard]] std::int32_t receive_state() const noexcept { return rx_state_; }
    /// Change or advance the state slots between ticks; these calls do not
    /// rewrite a partially written frame or change queued received frames.
    void set_send_state(std::int32_t state) noexcept { tx_state_ = state; }
    void set_receive_state(std::int32_t state) noexcept { rx_state_ = state; }
    void advance_send_state() noexcept { tx_state_ = next_state(tx_state_); }
    void advance_receive_state() noexcept { rx_state_ = next_state(rx_state_); }

    /// Callbacks run inline. Keep captured objects alive, do not throw, and
    /// defer changes to the connection or hooks until `open()` or `tick()` returns.
    /// Fires when `tick()` completes a pending connect, not for immediate success.
    std::function<void()> on_connected;
    /// Borrows the newly queued plaintext frame, including its header. Copy it
    /// to retain it beyond the callback. Notification does not dequeue the frame.
    std::function<void(std::span<const std::uint8_t>)> on_message;
    /// Fires on failure, including invalid frames and peer EOF. The error
    /// value is the current `last_socket_error()`, which may be unrelated to
    /// failures that did not come from an OS error.
    std::function<void(int)> on_error;
    /// Fires on peer EOF, before `on_error`, not on explicit `close()`.
    std::function<void()> on_closed;

private:
    static constexpr std::size_t kQueueLimit = 32;
    static constexpr std::size_t kQueueCapacity = 0x4000;

    struct PendingSend {
        std::int32_t type;
        std::vector<std::uint8_t> payload;
    };

    void fail() noexcept;
    void clear_writes() noexcept;
    void read_frames();
    void write_frames();
    bool decode_expect(std::span<std::uint8_t> frame, std::int32_t expected_state) noexcept;

    TcpSocket socket_;
    TcpStatus status_ = TcpStatus::Closed;
    std::int32_t rx_state_ = kServerSeed;
    std::int32_t tx_state_ = kClientSeed;
    std::array<std::uint8_t, kMaxFrameSize> rx_bytes_{};
    std::array<std::uint8_t, kMaxFrameSize> tx_bytes_{};
    std::size_t rx_filled_ = 0;
    std::size_t rx_length_ = 0;
    std::size_t tx_written_ = 0;
    std::size_t queued_bytes_ = 0;
    std::deque<PendingSend> writes_;
    std::deque<std::vector<std::uint8_t>> reads_;
};

}  // namespace sps
