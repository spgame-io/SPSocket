#include "SPSocket/ClientTcpConnection.hpp"

#include <algorithm>
#include <bit>
#include <utility>

namespace sps {
namespace {

constexpr std::size_t kPrefixSize = 4;
constexpr std::size_t kIoBudget = 64;

std::uint32_t read_word(std::span<const std::uint8_t, 4> bytes) noexcept {
    return static_cast<std::uint32_t>(bytes[0]) |
           (static_cast<std::uint32_t>(bytes[1]) << 8) |
           (static_cast<std::uint32_t>(bytes[2]) << 16) |
           (static_cast<std::uint32_t>(bytes[3]) << 24);
}

}  // namespace

ClientTcpConnection::~ClientTcpConnection() {
    close();
}

bool ClientTcpConnection::open(std::string_view ipv4, std::uint16_t port) {
    close();
    const auto result = socket_.open(ipv4, port);
    if (result == SocketConnect::Failed) {
        fail();
        return false;
    }
    status_ = result == SocketConnect::Connected ? TcpStatus::Connected : TcpStatus::Connecting;
    return true;
}

void ClientTcpConnection::close() noexcept {
    socket_.close();
    status_ = TcpStatus::Closed;
    reads_.clear();
    clear_writes();
    rx_state_ = kServerSeed;
    tx_state_ = kClientSeed;
    rx_filled_ = rx_length_ = tx_written_ = 0;
}

void ClientTcpConnection::fail() noexcept {
    socket_.close();
    status_ = TcpStatus::Failed;
    clear_writes();
}

void ClientTcpConnection::clear_writes() noexcept {
    writes_.clear();
}

TcpStatus ClientTcpConnection::status() const noexcept {
    return status_ == TcpStatus::Failed && !reads_.empty() ? TcpStatus::Connected : status_;
}

void ClientTcpConnection::tick() {
    if (status_ == TcpStatus::Connecting) {
        const auto result = socket_.poll_connect();
        if (result == SocketConnect::Pending) return;
        if (result == SocketConnect::Failed) {
            fail();
            return;
        }
        status_ = TcpStatus::Connected;
    }
    if (status_ == TcpStatus::Connected) read_frames();
    if (status_ == TcpStatus::Connected) write_frames();
}

bool ClientTcpConnection::send(std::int32_t type, std::span<const std::uint8_t> payload) {
    if (status_ != TcpStatus::Connected || type <= 0 || writes_.size() == kQueueLimit ||
        payload.size() > kMaxFrameSize - kMessageHeaderSize || payload.size() % 4 != 0) {
        return false;
    }
    writes_.push_back({type, {payload.begin(), payload.end()}});
    return true;
}

std::optional<std::vector<std::uint8_t>> ClientTcpConnection::receive() {
    if (reads_.empty()) return std::nullopt;
    auto frame = std::move(reads_.front());
    reads_.pop_front();
    return frame;
}

bool ClientTcpConnection::decode_expect(std::span<std::uint8_t> frame, std::int32_t expected_state) noexcept {
    // Original Windows client: inverse of the server's ~rotl3 send transform.
    const auto header = decrypt_server_frame(frame, Transform::WindowsClient);
    return header && header->state == expected_state;
}

void ClientTcpConnection::read_frames() {
    for (std::size_t step = 0; step < kIoBudget && reads_.size() < kQueueLimit; ++step) {
        const auto target = rx_length_ == 0 ? kPrefixSize : rx_length_;
        const auto remaining = std::span{rx_bytes_}.subspan(rx_filled_, target - rx_filled_);
        const auto [result, count] = socket_.read(remaining);
        if (result != SocketIo::Progress) {
            if (result != SocketIo::Retry) fail();
            return;
        }
        rx_filled_ += count;
        if (rx_filled_ != target) continue;
        if (rx_length_ == 0) {
            rx_length_ = read_word(std::span{rx_bytes_}.first<kPrefixSize>());
            if (!is_valid_size(rx_length_)) {
                fail();
                return;
            }
            continue;
        }
        const auto frame = std::span{rx_bytes_}.first(rx_length_);
        if (!decode_expect(frame, rx_state_)) {
            fail();
            return;
        }
        reads_.emplace_back(frame.begin(), frame.end());
        rx_state_ = next_state(rx_state_);
        rx_filled_ = rx_length_ = 0;
    }
}

void ClientTcpConnection::write_frames() {
    for (std::size_t step = 0; step < kIoBudget && !writes_.empty(); ++step) {
        auto& [type, payload] = writes_.front();
        const auto frame = std::span{tx_bytes_}.first(kMessageHeaderSize + payload.size());
        if (tx_written_ == 0) {
            const MessageHeader header{static_cast<std::int32_t>(frame.size()), type, kThirdField, 0,
                                       tx_state_};
            const auto header_bytes = encode_header(header);
            std::copy(header_bytes.begin(), header_bytes.end(), frame.begin());
            std::copy(payload.begin(), payload.end(), frame.begin() + static_cast<std::ptrdiff_t>(kMessageHeaderSize));
            if (!encrypt_frame(frame, Transform::WindowsClient)) {
                fail();
                return;
            }
        }
        const auto [result, count] = socket_.write(frame.subspan(tx_written_));
        if (result != SocketIo::Progress) {
            if (result != SocketIo::Retry) fail();
            return;
        }
        if (tx_written_ == 0) tx_state_ = next_state(tx_state_);
        tx_written_ += count;
        if (tx_written_ == frame.size()) {
            tx_written_ = 0;
            writes_.pop_front();
        }
    }
}

}  // namespace sps
