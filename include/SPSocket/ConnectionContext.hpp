#pragma once

#include <cstdint>

#include "SPSocket/Buffers.hpp"

namespace sps {

inline constexpr std::uintptr_t kInvalidSocketHandle = static_cast<std::uintptr_t>(-1);

/// Owns send and receive buffers, state slots, and message-count bookkeeping.
/// Stores a socket identifier without owning or checking the native socket.
class ConnectionContext {
public:
    ConnectionContext() = default;
    ConnectionContext(std::uintptr_t socket, std::uint32_t message_limit) noexcept {
        new_object(socket, message_limit);
    }

    /// Marks the context present, stores the identifier and per-second limit,
    /// and resets the buffers, states, and counters.
    void new_object(std::uintptr_t socket, std::uint32_t message_limit) noexcept;

    /// Marks the context absent and resets the identifier, states, and token
    /// count. Leaves buffers and message-count bookkeeping intact.
    void delete_object() noexcept;

    /// Resets only the send and receive states to unseeded.
    void init_state() noexcept;

    /// Tests context presence and the stored identifier, not socket liveness.
    [[nodiscard]] bool is_valid() const noexcept {
        return exists_ && socket_ != kInvalidSocketHandle;
    }
    [[nodiscard]] bool is_exist() const noexcept { return exists_; }
    [[nodiscard]] std::uintptr_t socket() const noexcept { return socket_; }

    /// Buffer references borrow storage from this context.
    [[nodiscard]] SendBuffer& send_buffer() noexcept { return send_buffer_; }
    [[nodiscard]] const SendBuffer& send_buffer() const noexcept { return send_buffer_; }
    [[nodiscard]] RecvBuffer& recv_buffer() noexcept { return recv_buffer_; }
    [[nodiscard]] const RecvBuffer& recv_buffer() const noexcept { return recv_buffer_; }

    [[nodiscard]] std::int32_t send_server_state() const noexcept { return send_server_state_; }
    void set_send_server_state(std::int32_t state) noexcept { send_server_state_ = state; }
    void advance_send_server_state() noexcept;

    [[nodiscard]] std::int32_t receive_server_state() const noexcept { return receive_server_state_; }
    void set_receive_server_state(std::int32_t state) noexcept { receive_server_state_ = state; }
    void advance_receive_server_state() noexcept;

    /// Records a message using the caller's monotonic time in milliseconds.
    /// With a nonzero limit, the first call (or a call at least 1,000 ms after
    /// the window started) sets the count to one and returns true. Later calls
    /// in that window increment the count and return whether it is below the
    /// limit.
    /// A zero limit always returns true without updating the counter.
    [[nodiscard]] bool update_message_count(std::uint32_t now_ms) noexcept;
    [[nodiscard]] std::uint32_t received_message_count() const noexcept { return message_count_; }
    [[nodiscard]] std::uint32_t message_limit() const noexcept { return message_limit_; }

    /// Independent counter managed by the caller, not part of message counting.
    [[nodiscard]] std::int32_t magic_token_count() const noexcept { return magic_count_; }
    void add_magic_token() noexcept { ++magic_count_; }
    void clear_magic_token() noexcept { magic_count_ = 0; }

private:
    bool exists_ = false;
    std::uintptr_t socket_ = kInvalidSocketHandle;
    SendBuffer send_buffer_{};
    RecvBuffer recv_buffer_{};
    std::int32_t send_server_state_ = -1;
    std::int32_t receive_server_state_ = -1;
    bool message_window_initialized_ = false;
    std::uint32_t last_time_ms_ = 0;
    std::uint32_t message_count_ = 0;
    std::uint32_t message_limit_ = 0;
    std::int32_t magic_count_ = 0;
};

}  // namespace sps
