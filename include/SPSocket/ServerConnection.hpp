#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <span>
#include <vector>

#include "SPSocket/Codec.hpp"
#include "SPSocket/ConnectionContext.hpp"

namespace sps {

/// Parses client frames and queues encoded server replies. Owns the buffers
/// but no socket; the caller feeds stream bytes and drains the send queue.
class ServerConnection {
public:
    static constexpr std::size_t kQueueCapacity = 0x4000;  ///< Outbound frame bytes, including headers.

    ServerConnection() noexcept { set_states(kServerSeed, kStateUnseeded); }

    /// Feeds stream bytes, retaining incomplete frames between calls and
    /// queuing complete plaintext frames in order. Drain them with `pop_frame()`;
    /// there is no receive queue limit. False latches or reports failure until
    /// `reset()`. Frames queued before the failure remain queued.
    bool feed(std::span<const std::uint8_t> bytes);

    [[nodiscard]] bool has_frame() const noexcept { return !received_.empty(); }
    /// Transfers the oldest plaintext frame, including its header. Requires `has_frame()`.
    [[nodiscard]] std::vector<std::uint8_t> pop_frame();

    /// Copies and encodes a complete plaintext frame using the current
    /// send state and transform. True advances the send state and, if the
    /// receive state is unseeded, initializes it to the advanced value.
    /// False means the frame was not queued (invalid frame, capacity, or failure).
    bool queue_message(std::span<const std::uint8_t> frame);

    [[nodiscard]] bool has_pending_write() const noexcept { return !writes_.empty(); }
    /// Borrows the unwritten suffix of the first queued frame, or an empty
    /// span. Reacquire after consuming bytes or resetting the connection.
    [[nodiscard]] std::span<const std::uint8_t> front_write() const noexcept;
    /// Consumes at most the remainder of the first frame; never spans frames.
    void consume_write(std::size_t bytes) noexcept;

    /// Sum of full queued frame sizes. A partially consumed frame counts in
    /// full until removed, so this can exceed the bytes left to write.
    [[nodiscard]] std::size_t pending_bytes() const noexcept { return pending_bytes_; }
    [[nodiscard]] std::size_t queued_frames() const noexcept { return writes_.size(); }
    [[nodiscard]] bool failed() const noexcept { return failed_; }
    /// Starts at `Legacy` and is updated when an inbound transform validates.
    [[nodiscard]] Transform transform() const noexcept { return transform_; }
    [[nodiscard]] std::int32_t receive_state() const noexcept {
        return context_.receive_server_state();
    }
    [[nodiscard]] std::int32_t send_state() const noexcept { return context_.send_server_state(); }

    /// Replaces the state slots without changing queued frames or parser state.
    void set_states(std::int32_t send_state, std::int32_t receive_state) noexcept {
        context_.set_send_server_state(send_state);
        context_.set_receive_server_state(receive_state);
    }

    /// Sets send state to `socket_value` and receive state to its successor.
    /// Returns false if failed or if send state is not `kStateUnseeded`.
    bool seed_states_from_socket(std::int32_t socket_value) noexcept;

    /// Drops both queues and any partial frame, clears failure, and restores
    /// `Legacy` mode, `kServerSeed` for sends, and `kStateUnseeded` for receives.
    void reset() noexcept;

private:
    friend class TcpServer;
    ServerConnection(std::uintptr_t socket, std::uint32_t message_limit) noexcept
        : context_(socket, message_limit) {
        set_states(kServerSeed, kStateUnseeded);
    }

    bool fail() noexcept;

    ConnectionContext context_;
    Transform transform_ = Transform::Legacy;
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
