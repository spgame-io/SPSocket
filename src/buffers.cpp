#include "SPSocket/Buffers.hpp"

#include <cstring>

namespace sps {
namespace {

std::int32_t read_size(const std::uint8_t* bytes) noexcept {
    const auto value = static_cast<std::uint32_t>(bytes[0]) |
                       (static_cast<std::uint32_t>(bytes[1]) << 8) |
                       (static_cast<std::uint32_t>(bytes[2]) << 16) |
                       (static_cast<std::uint32_t>(bytes[3]) << 24);
    return static_cast<std::int32_t>(value);
}

}  // namespace

void RecvBuffer::init() noexcept {
    data_.fill(0);
    received_ = 0;
}

void RecvBuffer::update_recv_data(std::size_t count) noexcept {
    if (count > kCapacity - received_) count = kCapacity - received_;
    received_ += count;
}

void RecvBuffer::update_buffer() noexcept {
    if (received_ < 4) return;
    const auto size = read_size(data_.data());
    if (size <= 0) {
        received_ = 0;
        return;
    }
    const auto frame = static_cast<std::size_t>(size);
    if (frame >= received_) {
        // No tail can be compacted when the declared length reaches or
        // exceeds the buffered byte count.
        received_ = 0;
        return;
    }
    std::memmove(data_.data(), data_.data() + frame, received_ - frame);
    received_ -= frame;
}

bool RecvBuffer::is_all_recv_msg() const noexcept {
    if (received_ < 4) return false;
    const auto size = read_size(data_.data());
    return size >= 0 && static_cast<std::size_t>(size) <= received_;
}

void SendBuffer::init() noexcept {
    data_.fill(0);
    count_ = 0;
    blocked_ = false;
}

bool SendBuffer::enqueue(const std::uint8_t* bytes, std::size_t count) noexcept {
    if (bytes == nullptr && count != 0) return false;
    if (count > kCapacity || count_ > kCapacity - count) return false;
    if (count != 0) std::memcpy(data_.data() + count_, bytes, count);
    count_ += count;
    return true;
}

int SendBuffer::dequeue(std::size_t count) noexcept {
    if (count >= count_) {
        count_ = 0;
    } else {
        std::memmove(data_.data(), data_.data() + count, count_ - count);
        count_ -= count;
    }
    return static_cast<int>(count_);
}

}  // namespace sps
