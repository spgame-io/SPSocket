#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
namespace sps {

inline constexpr std::size_t kBufferCapacity = 0x4000;

/// Owns fixed-capacity receive storage. Write into `buffer_ptr()`, commit the
/// bytes with `update_recv_data()`, and inspect the buffered prefix with `data()`.
/// Pointers and spans borrow storage; reacquire them after changing the buffer.
class RecvBuffer {
public:
    static constexpr std::size_t kCapacity = kBufferCapacity;

    RecvBuffer() = default;

    /// Zeros storage and resets the committed byte count.
    void init() noexcept;
    void clear() noexcept { init(); }

    /// Start of the free tail; do not dereference it when the buffer is full.
    [[nodiscard]] std::uint8_t* buffer_ptr() noexcept {
        return data_.data() + received_;
    }
    [[nodiscard]] const std::uint8_t* buffer_ptr() const noexcept {
        return data_.data() + received_;
    }

    /// Bytes available for writing at `buffer_ptr()`.
    [[nodiscard]] int current_buffer_size() const noexcept {
        return static_cast<int>(kCapacity - received_);
    }

    /// Bytes committed from the start of the buffer.
    [[nodiscard]] int received_size() const noexcept {
        return static_cast<int>(received_);
    }

    /// Start of storage, even when no bytes are committed.
    [[nodiscard]] std::uint8_t* msg_ptr() noexcept { return data_.data(); }
    [[nodiscard]] const std::uint8_t* msg_ptr() const noexcept { return data_.data(); }

    [[nodiscard]] std::span<std::uint8_t> data() noexcept {
        return {data_.data(), received_};
    }
    [[nodiscard]] std::span<const std::uint8_t> data() const noexcept {
        return {data_.data(), received_};
    }

    /// Commits `count` bytes already written, clamped to the free capacity.
    void update_recv_data(std::size_t count) noexcept;

    /// Consumes the leading length and compacts any remaining bytes. Call after
    /// validating a complete frame. With fewer than four bytes this does nothing;
    /// a nonpositive length or one at least as large as the count empties the buffer.
    void update_buffer() noexcept;

    /// Checks only that a four-byte length is present and its nonnegative value
    /// fits in the committed bytes. This is not frame validation.
    [[nodiscard]] bool is_all_recv_msg() const noexcept;

private:
    std::array<std::uint8_t, kCapacity> data_{};
    std::size_t received_ = 0;
};

/// Owns a fixed-capacity FIFO of bytes, with no frame or socket I/O semantics.
class SendBuffer {
public:
    static constexpr std::size_t kCapacity = kBufferCapacity;

    SendBuffer() = default;

    /// Zeros storage and clears the byte count and blocked flag.
    void init() noexcept;
    void clear() noexcept { init(); }

    /// Copies `count` bytes from non-overlapping storage. Returns false without
    /// appending if capacity would be exceeded or `data` is null with nonzero count.
    [[nodiscard]] bool enqueue(const std::uint8_t* data, std::size_t count) noexcept;
    [[nodiscard]] bool enqueue(std::span<const std::uint8_t> data) noexcept {
        return enqueue(data.data(), data.size());
    }

    /// Contiguous readable bytes at `queue_ptr()`.
    [[nodiscard]] int rest_count() noexcept {
        return static_cast<int>(count_);
    }
    /// Borrowed storage; the first `pending()` bytes are queued. Dequeuing can
    /// shift the data at this address.
    [[nodiscard]] std::uint8_t* queue_ptr() noexcept {
        return data_.data();
    }
    [[nodiscard]] const std::uint8_t* queue_ptr() const noexcept {
        return data_.data();
    }

    /// Discards up to count bytes and returns the remaining queued byte count.
    int dequeue(std::size_t count) noexcept;

    /// Caller-managed flag; it does not prevent enqueue or dequeue.
    void set_blocked(bool blocked) noexcept { blocked_ = blocked; }
    [[nodiscard]] bool is_blocked() const noexcept { return blocked_; }

    [[nodiscard]] std::size_t pending() const noexcept { return count_; }

private:
    std::array<std::uint8_t, kCapacity> data_{};
    std::size_t count_ = 0;
    bool blocked_ = false;
};

}  // namespace sps
