#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "SPSocket/Codec.hpp"
#include "SPSocket/TcpSocket.hpp"

namespace sps {

enum class TcpStatus { Closed, Connecting, Connected, Failed };

/// Single-threaded client TCP connection for the recovered wire protocol.
/// Native socket ownership and wire safety live here; application policy and
/// the frame loop remain in the caller.
class ClientTcpConnection {
public:
    ClientTcpConnection() = default;
    ~ClientTcpConnection();
    ClientTcpConnection(const ClientTcpConnection&) = delete;
    ClientTcpConnection& operator=(const ClientTcpConnection&) = delete;

    [[nodiscard]] bool open(std::string_view ipv4, std::uint16_t port);
    void close() noexcept;
    [[nodiscard]] TcpStatus status() const noexcept;
    void tick();

    [[nodiscard]] bool send(std::int32_t type, std::span<const std::uint8_t> payload);
    [[nodiscard]] std::optional<std::vector<std::uint8_t>> receive();

private:
    static constexpr std::size_t kQueueLimit = 32;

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
    std::deque<PendingSend> writes_;
    std::deque<std::vector<std::uint8_t>> reads_;
};

}  // namespace sps
