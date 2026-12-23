#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <span>
#include <vector>

#include "SPSocket/Codec.hpp"

namespace sps {

/// Server-side connection state machine: incremental frame parsing, transform
/// detection, state validation, and an ordered outbound frame queue. Socket I/O
/// and server policy (authentication, deadlines, dispatch) stay outside.
class ServerConnection {
public:
    ServerConnection() = default;

    /// Feed raw socket bytes. Returns false on a framing or protocol error.
    bool feed(std::span<const std::uint8_t> bytes);

    [[nodiscard]] bool has_frame() const noexcept { return !received_.empty(); }
    [[nodiscard]] std::vector<std::uint8_t> pop_frame();

    /// Queue a complete plaintext frame. The state field is assigned by the
    /// connection, then checksum/transform are applied.
    bool queue_message(std::span<const std::uint8_t> frame);

    [[nodiscard]] bool has_pending_write() const noexcept { return !writes_.empty(); }
    [[nodiscard]] std::span<const std::uint8_t> front_write() const noexcept;
    void consume_write(std::size_t bytes) noexcept;

    [[nodiscard]] std::size_t pending_bytes() const noexcept { return pending_bytes_; }
    [[nodiscard]] std::size_t queued_frames() const noexcept { return writes_.size(); }
    [[nodiscard]] bool failed() const noexcept { return failed_; }
    [[nodiscard]] Transform transform() const noexcept { return transform_; }
    [[nodiscard]] std::int32_t receive_state() const noexcept { return receive_state_; }
    [[nodiscard]] std::int32_t send_state() const noexcept { return send_state_; }

    void reset() noexcept;

private:
    bool fail() noexcept;

    Transform transform_ = Transform::Legacy;
    std::int32_t receive_state_ = kStateUnseeded;
    std::int32_t send_state_ = kServerSeed;
    bool failed_ = false;

    std::array<std::uint8_t, 4> prefix_{};
    std::size_t prefix_filled_ = 0;
    std::vector<std::uint8_t> rx_frame_;
    std::size_t rx_length_ = 0;
    std::deque<std::vector<std::uint8_t>> received_;

    std::deque<std::vector<std::uint8_t>> writes_;
    std::size_t write_offset_ = 0;
    std::size_t pending_bytes_ = 0;
};

}  // namespace sps
