#include "SPSocket/ConnectionContext.hpp"

#include "SPSocket/Codec.hpp"

namespace sps {

void ConnectionContext::new_object(std::uintptr_t socket, std::uint32_t message_limit) noexcept {
    exists_ = true;
    socket_ = socket;
    recv_buffer_.init();
    send_buffer_.init();
    send_server_state_ = -1;
    receive_server_state_ = -1;
    message_window_initialized_ = false;
    message_count_ = 0;
    message_limit_ = message_limit;
    magic_count_ = 0;
}

void ConnectionContext::delete_object() noexcept {
    exists_ = false;
    socket_ = kInvalidSocketHandle;
    send_server_state_ = -1;
    receive_server_state_ = -1;
    magic_count_ = 0;
}

void ConnectionContext::init_state() noexcept {
    send_server_state_ = -1;
    receive_server_state_ = -1;
}

void ConnectionContext::advance_send_server_state() noexcept {
    send_server_state_ = next_state(send_server_state_);
}

void ConnectionContext::advance_receive_server_state() noexcept {
    receive_server_state_ = next_state(receive_server_state_);
}

bool ConnectionContext::update_message_count(std::uint32_t now_ms) noexcept {
    if (message_limit_ == 0) return true;
    // Use elapsed unsigned milliseconds so the window can cross clock wraparound.
    if (!message_window_initialized_ || now_ms - last_time_ms_ >= 1000u) {
        message_window_initialized_ = true;
        last_time_ms_ = now_ms;
        message_count_ = 1;
        return true;
    }
    ++message_count_;
    return message_count_ < message_limit_;
}

}  // namespace sps
