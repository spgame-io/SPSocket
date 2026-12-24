#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "SPSocket/Codec.hpp"
#include "SPSocket/TcpSocket.hpp"

namespace sps {

/// Maximum IPv4 UDP payload and the size of the raw receive buffer.
inline constexpr std::size_t kUdpReceiveCapacity = 65535 - 20 - 8;
/// Initial send state used by `send_frame()` when the state is unseeded.
inline constexpr std::int32_t kUdpDefaultSendState = 41;

/// Status codes delivered by `UdpSocket::on_error`.
inline constexpr int kMessageErrorInvalid = kStatusInvalidMessage;
inline constexpr int kMessageErrorState = kStatusInvalidState;

/// Numeric IPv4 address text and port in host byte order.
struct UdpEndpoint {
    std::string ip;
    std::uint16_t port = 0;

    bool operator==(const UdpEndpoint& other) const = default;
};

/// Owns its source endpoint and bytes: raw data or a complete plaintext frame,
/// depending on the receive function.
struct UdpDatagram {
    UdpEndpoint peer;
    std::vector<std::uint8_t> frame;
};

/// Owns an unconnected, nonblocking IPv4 datagram socket. Moving transfers
/// the socket, state, endpoint observations, and error hook. No send queue.
class UdpSocket {
public:
    UdpSocket() = default;
    ~UdpSocket();
    UdpSocket(const UdpSocket&) = delete;
    UdpSocket& operator=(const UdpSocket&) = delete;
    UdpSocket(UdpSocket&& other) noexcept;
    UdpSocket& operator=(UdpSocket&& other) noexcept;

    /// Replaces any current socket and binds all IPv4 interfaces. Port zero
    /// requests an OS-assigned port. A successful open resets frame state and
    /// endpoint observations.
    [[nodiscard]] bool open(std::uint16_t port, const TcpSocketOptions& options = {}) noexcept;
    /// Releases the socket and clears `local_port()`. Leaves frame state,
    /// endpoint observations, and callbacks unchanged.
    void close() noexcept;

    [[nodiscard]] bool is_open() const noexcept {
        return handle_ != kInvalidHandle;
    }
    /// Bound port in host byte order, or zero when closed. If querying the
    /// bound port fails, returns the port requested at `open()`.
    [[nodiscard]] std::uint16_t local_port() const noexcept { return bound_port_; }

    /// Attempts one datagram send without frame processing, up to 65,507 bytes
    /// of IPv4 UDP payload. True means all bytes were accepted by the OS, not
    /// that the peer received them.
    [[nodiscard]] bool send_raw(std::string_view ipv4, std::uint16_t port,
                                std::span<const std::uint8_t> data) noexcept;
    /// Reads once without frame validation. An empty datagram is a result;
    /// `nullopt` means no datagram was read.
    [[nodiscard]] std::optional<UdpDatagram> receive_raw() noexcept;

    /// Encodes and sends a copy of a complete plaintext frame, leaving the
    /// input unchanged. Returns false for invalid length or send failure.
    /// Send state advances after encoding, even if the OS then rejects the send.
    [[nodiscard]] bool send_frame(std::string_view ipv4, std::uint16_t port,
                                  std::span<std::uint8_t> frame) noexcept;

    /// Builds a plaintext frame and delegates to `send_frame()`. Payload size
    /// must be divisible by four (zero is allowed); the receiver validates type.
    [[nodiscard]] bool send_message(std::string_view ipv4, std::uint16_t port, std::int32_t type,
                                    std::span<const std::uint8_t> payload) noexcept;

    /// Polls once and returns a validated plaintext frame, or `nullopt` when
    /// `receive_raw()` returns no datagram or the frame is rejected. A frame is
    /// rejected if its endpoint matches `last_accepted()` and its state matches
    /// `receive_state()`. A successful receive stores the accepted frame's state.
    [[nodiscard]] std::optional<UdpDatagram> receive_frame() noexcept;

    [[nodiscard]] std::int32_t send_state() const noexcept { return send_state_; }
    void set_send_state(std::int32_t state) noexcept { send_state_ = state; }
    [[nodiscard]] std::int32_t receive_state() const noexcept { return receive_state_; }
    void set_receive_state(std::int32_t state) noexcept { receive_state_ = state; }

    /// Endpoint of the last raw receive, even if frame validation
    /// rejected it. Both endpoint accessors borrow storage from this socket.
    [[nodiscard]] const UdpEndpoint& recent_received() const noexcept { return recent_; }
    /// Endpoint of the last datagram accepted by `receive_frame()`.
    [[nodiscard]] const UdpEndpoint& last_accepted() const noexcept { return accepted_; }

    /// Resolves the local hostname to IPv4 text; may block. Falls back to
    /// `127.0.0.1` on failure. This is not a bound-interface query.
    [[nodiscard]] static std::string local_ipv4();

    /// Called inline by `receive_frame()` for an invalid frame
    /// (`kMessageErrorInvalid`) or a repeated endpoint/state (`kMessageErrorState`).
    /// Not a socket I/O error hook. Keep captures alive, do not throw, and
    /// defer mutations of this socket or hook until after `receive_frame()` returns.
    std::function<void(int)> on_error;

    /// Reports native open, send, and receive failures using Winsock-style
    /// error codes. Would-block, interruption, and argument rejection are
    /// not reported. Runs inline; do not throw or mutate this socket or hook.
    std::function<void(int)> on_socket_error;

private:
    static constexpr std::uintptr_t kInvalidHandle = static_cast<std::uintptr_t>(-1);

    bool fail_open(int error) noexcept;
    void report_io_error(int error) noexcept;

    std::uintptr_t handle_ = kInvalidHandle;
    std::uint16_t bound_port_ = 0;
    std::int32_t send_state_ = -1;
    std::int32_t receive_state_ = -1;
    UdpEndpoint recent_{};
    UdpEndpoint accepted_{};
};

}  // namespace sps
