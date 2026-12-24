#include "SPSocket/ServerConnection.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <utility>

namespace sps {
namespace {

std::uint32_t read_le(const std::array<std::uint8_t, 4>& bytes) noexcept {
    return static_cast<std::uint32_t>(bytes[0]) |
           (static_cast<std::uint32_t>(bytes[1]) << 8) |
           (static_cast<std::uint32_t>(bytes[2]) << 16) |
           (static_cast<std::uint32_t>(bytes[3]) << 24);
}

}  // namespace

bool ServerConnection::fail() noexcept {
    failed_ = true;
    prefix_filled_ = 0;
    rx_frame_.clear();
    rx_length_ = 0;
    return false;
}

bool ServerConnection::feed(std::span<const std::uint8_t> bytes) {
    if (failed_) return false;
    while (!bytes.empty()) {
        if (rx_length_ == 0) {
            const auto count = std::min(prefix_.size() - prefix_filled_, bytes.size());
            std::copy_n(bytes.begin(), count, prefix_.begin() + static_cast<std::ptrdiff_t>(prefix_filled_));
            prefix_filled_ += count;
            bytes = bytes.subspan(count);
            if (prefix_filled_ < prefix_.size()) return true;

            // Check the declared length before buffering the rest of the frame.
            const auto length = read_le(prefix_);
            if (!is_valid_size(length)) return fail();
            rx_length_ = length;
            rx_frame_.assign(prefix_.begin(), prefix_.end());
        }

        const auto count = std::min(rx_length_ - rx_frame_.size(), bytes.size());
        rx_frame_.insert(rx_frame_.end(), bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(count));
        bytes = bytes.subspan(count);
        if (rx_frame_.size() < rx_length_) continue;

        const auto packet = std::span(rx_frame_);
        Transform detected = transform_;
        const auto header = detect_and_decrypt_client_frame(packet, &detected);
        if (!header) return fail();
        transform_ = detected;
        // WindowsClient mode derives the next receive state from the decoded header.
        if (transform_ == Transform::Legacy && header->state != receive_state()) return fail();
        context_.set_receive_server_state(next_state(header->state));
        received_.push_back(std::move(rx_frame_));
        rx_frame_.clear();
        rx_length_ = 0;
        prefix_filled_ = 0;
    }
    return true;
}

std::vector<std::uint8_t> ServerConnection::pop_frame() {
    auto frame = std::move(received_.front());
    received_.pop_front();
    return frame;
}

bool ServerConnection::queue_message(std::span<const std::uint8_t> frame) {
    if (failed_ || !is_valid_size(frame.size()) || frame.size() > kQueueCapacity ||
        pending_bytes_ > kQueueCapacity - frame.size()) {
        return false;
    }
    const auto header = decode_header(frame);
    if (!header || header->size != static_cast<std::int32_t>(frame.size()) ||
        header->thirdField != kThirdField || header->type <= 0) {
        return false;
    }

    std::vector<std::uint8_t> bytes(frame.begin(), frame.end());
    const auto state = send_state();
    const auto state_bytes = encode_header(MessageHeader{header->size, header->type, header->thirdField,
                                                         header->checksum, state});
    std::memcpy(bytes.data() + offsetof(MessageHeader, state),
                state_bytes.data() + offsetof(MessageHeader, state), sizeof(state));
    if (!encrypt_frame(bytes, transform_)) return fail();

    writes_.push_back(std::move(bytes));
    pending_bytes_ += writes_.back().size();
    context_.advance_send_server_state();
    if (receive_state() == kStateUnseeded) context_.set_receive_server_state(send_state());
    return true;
}

std::span<const std::uint8_t> ServerConnection::front_write() const noexcept {
    if (writes_.empty()) return {};
    return std::span(writes_.front()).subspan(write_offset_);
}

void ServerConnection::consume_write(std::size_t bytes) noexcept {
    if (writes_.empty()) return;
    auto& front = writes_.front();
    write_offset_ += std::min(bytes, front.size() - write_offset_);
    if (write_offset_ != front.size()) return;
    // Release the capacity charge only once the frame leaves the queue.
    pending_bytes_ -= front.size();
    writes_.pop_front();
    write_offset_ = 0;
}

bool ServerConnection::seed_states_from_socket(std::int32_t socket_value) noexcept {
    if (failed_ || send_state() != kStateUnseeded) return false;
    set_states(socket_value, next_state(socket_value));
    return true;
}

void ServerConnection::reset() noexcept {
    transform_ = Transform::Legacy;
    set_states(kServerSeed, kStateUnseeded);
    failed_ = false;
    prefix_filled_ = 0;
    rx_frame_.clear();
    rx_length_ = 0;
    received_.clear();
    writes_.clear();
    write_offset_ = 0;
    pending_bytes_ = 0;
}

}  // namespace sps
