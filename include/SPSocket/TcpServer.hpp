#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "SPSocket/ConnectionContext.hpp"
#include "SPSocket/ServerConnection.hpp"
#include "SPSocket/TcpSocket.hpp"

namespace sps {

struct TcpServerOptions {
    int backlog = 0xc8;               ///< Pending-connection backlog passed to `TcpListener`.
    std::size_t max_connections = 0;  ///< Active connection cap; zero disables it.
    std::uint32_t message_limit = 0;  ///< Per-connection messages per second; zero disables counting.
    /// Optionally seeds the 32-bit wire state from the low 32 bits of the
    /// accepted native handle before peer I/O. Peer IDs retain the full handle.
    bool seed_states_from_socket = false;
    TcpSocketOptions socket{};        ///< Buffer settings applied to the listener.
};

/// Owns a nonblocking IPv4 listener and its accepted TCP streams. Call `tick()`
/// from one event loop; application policy and deadlines belong to the caller.
class TcpServer {
public:
    TcpServer() = default;
    ~TcpServer();
    TcpServer(const TcpServer&) = delete;
    TcpServer& operator=(const TcpServer&) = delete;

    /// Closes the existing listener and peers before opening a new listener.
    /// Omitted or empty address means all IPv4 interfaces. Port zero requests
    /// an OS-assigned port; read it with `local_port()` after success.
    [[nodiscard]] bool open(std::uint16_t port, const TcpServerOptions& options = {});
    [[nodiscard]] bool open(std::string_view ipv4, std::uint16_t port,
                            const TcpServerOptions& options = {});
    /// Drops all connections and queued data without flushing or firing hooks.
    /// Callback registrations are retained.
    void close() noexcept;

    [[nodiscard]] bool is_open() const noexcept { return listener_.is_open(); }
    [[nodiscard]] std::uint16_t local_port() const noexcept { return listener_.local_port(); }
    [[nodiscard]] std::size_t connection_count() const noexcept { return connections_.size(); }

    /// Accepts a bounded batch of pending connections, then services peer reads
    /// and writes in unspecified peer order. At the connection cap, closes the
    /// newly accepted stream and stops accepting for this tick without firing
    /// `on_accept` for that stream.
    void tick();

    /// Copies a complete plaintext frame for `socket` and attempts to flush.
    /// True permits data to remain queued for later ticks; it does not imply
    /// delivery. False means no matching peer, queue rejection, or write failure.
    [[nodiscard]] bool send(std::uintptr_t socket, std::span<const std::uint8_t> frame);
    /// Builds the header and delegates to `send()`. Requires a positive type
    /// and a payload length divisible by four (zero is allowed).
    [[nodiscard]] bool send_message(std::uintptr_t socket, std::int32_t type,
                                    std::span<const std::uint8_t> payload);

    /// Borrows a context, or returns `nullptr` if no entry matches. Reacquire
    /// after `tick()`, `send()`, or any other call that can add or remove peers.
    /// State slots and the message counter are live. The context's fixed-size
    /// buffers are standalone storage, not the framed I/O queues.
    [[nodiscard]] ConnectionContext* context(std::uintptr_t socket) noexcept;

    /// Hooks run inline. Keep captured objects alive, copy borrowed arguments
    /// you need to retain, do not throw, and defer `send()` and other mutations
    /// of this server until the call that invoked the hook has returned.
    /// `on_accept` receives a borrowed native handle and peer IPv4 text.
    std::function<void(std::uintptr_t, std::string_view)> on_accept;
    /// Receives a borrowed complete plaintext frame, including its header.
    std::function<void(std::uintptr_t, std::span<const std::uint8_t>)> on_message;
    /// Fires when peer service in `tick()` closes a connection, not on explicit
    /// `close()` or when a direct `send()` removes a peer on write failure.
    std::function<void(std::uintptr_t)> on_close;
    /// Reports a socket error, `kStatusInvalidMessage` for a feed failure, or
    /// `kStatusInvalidState` for a message-limit notification. The limit
    /// notification does not suppress `on_message` or close the connection.
    std::function<void(std::uintptr_t, int)> on_error;

private:
    struct Connection {
        Connection(TcpSocket&& new_socket, std::uintptr_t id, std::uint32_t message_limit)
            : socket(std::move(new_socket)), protocol(id, message_limit) {}

        TcpSocket socket;
        ServerConnection protocol;
        std::array<std::uint8_t, kMaxFrameSize> read_buffer{};
    };

    [[nodiscard]] Connection* find(std::uintptr_t socket) noexcept;
    void accept_pending();
    void remove_connection(std::size_t index);
    bool service(Connection& connection);
    void flush(Connection& connection);

    TcpListener listener_;
    TcpServerOptions options_{};
    std::vector<Connection> connections_;
};

}  // namespace sps
