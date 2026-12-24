#include "SPSocket/TcpServer.hpp"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <utility>

#include "SPSocket/Header.hpp"
#include "SPSocket/SocketError.hpp"

namespace sps {
namespace {

constexpr std::size_t kAcceptBudget = 64;

std::uint32_t now_ms() noexcept {
    const auto now = std::chrono::steady_clock::now().time_since_epoch();
    return static_cast<std::uint32_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(now).count());
}

}  // namespace

TcpServer::~TcpServer() {
    close();
}

bool TcpServer::open(std::uint16_t port, const TcpServerOptions& options) {
    return open("0.0.0.0", port, options);
}

bool TcpServer::open(std::string_view ipv4, std::uint16_t port, const TcpServerOptions& options) {
    close();
    options_ = options;
    return listener_.open(ipv4, port, options.backlog, options.socket);
}

void TcpServer::close() noexcept {
    listener_.close();
    connections_.clear();
}

TcpServer::Connection* TcpServer::find(std::uintptr_t socket) noexcept {
    const auto it = std::find_if(connections_.begin(), connections_.end(),
                                 [socket](const Connection& c) {
                                     return c.socket.native_handle() == socket;
                                 });
    return it == connections_.end() ? nullptr : &*it;
}

ConnectionContext* TcpServer::context(std::uintptr_t socket) noexcept {
    auto* connection = find(socket);
    return connection == nullptr ? nullptr : &connection->protocol.context_;
}

void TcpServer::accept_pending() {
    for (std::size_t step = 0; step < kAcceptBudget; ++step) {
        auto client = listener_.accept();
        if (!client) break;
        if (options_.max_connections != 0 && connections_.size() >= options_.max_connections) {
            break;
        }
        const auto id = client->native_handle();
        const auto peer = client->peer_ipv4();
        auto& connection = connections_.emplace_back(std::move(*client), id, options_.message_limit);
        if (options_.seed_states_from_socket) {
            const auto state = static_cast<std::int32_t>(id);
            connection.protocol.set_states(state, next_state(state));
        }
        if (on_accept) on_accept(id, peer);
    }
}

void TcpServer::remove_connection(std::size_t index) {
    if (index != connections_.size() - 1) connections_[index] = std::move(connections_.back());
    connections_.pop_back();
}

void TcpServer::flush(Connection& connection) {
    for (std::size_t step = 0; step < 64 && connection.protocol.has_pending_write(); ++step) {
        const auto pending = connection.protocol.front_write();
        const auto [result, count] = connection.socket.write(pending);
        if (result == SocketIo::Progress) {
            connection.protocol.consume_write(count);
            continue;
        }
        if (result == SocketIo::Retry) return;
        if (on_error) on_error(connection.socket.native_handle(), last_socket_error());
        connection.protocol.consume_write(pending.size());
        connection.socket.close();
        return;
    }
}

bool TcpServer::service(Connection& connection) {
    const auto id = connection.socket.native_handle();
    bool closed = false;
    for (std::size_t step = 0; step < 64; ++step) {
        const auto [result, count] = connection.socket.read(connection.read_buffer);
        if (result == SocketIo::Retry) break;
        if (result == SocketIo::Closed) {
            closed = true;
            break;
        }
        if (result == SocketIo::Failed) {
            if (on_error) on_error(id, last_socket_error());
            closed = true;
            break;
        }
        if (!connection.protocol.feed(std::span(connection.read_buffer).first(count))) {
            if (on_error) on_error(id, kStatusInvalidMessage);
            closed = true;
            break;
        }
        while (connection.protocol.has_frame()) {
            auto frame = connection.protocol.pop_frame();
            // The limit notifies the caller; it does not filter delivery.
            if (options_.message_limit != 0 &&
                !connection.protocol.context_.update_message_count(now_ms())) {
                if (on_error) on_error(id, kStatusInvalidState);
            }
            if (on_message) on_message(id, frame);
        }
        if (count < connection.read_buffer.size()) break;
    }
    if (!closed) {
        flush(connection);
        if (connection.socket.is_open()) return true;
    }
    connection.socket.close();
    connection.protocol.context_.delete_object();
    if (on_close) on_close(id);
    return false;
}

bool TcpServer::send(std::uintptr_t socket, std::span<const std::uint8_t> frame) {
    auto* connection = find(socket);
    if (connection == nullptr) return false;
    if (!connection->protocol.queue_message(frame)) return false;
    flush(*connection);
    if (!connection->socket.is_open()) {
        remove_connection(static_cast<std::size_t>(connection - connections_.data()));
        return false;
    }
    return true;
}

bool TcpServer::send_message(std::uintptr_t socket, std::int32_t type,
                             std::span<const std::uint8_t> payload) {
    if (type <= 0 || payload.size() > kMaxFrameSize - kMessageHeaderSize) return false;
    const auto size = kMessageHeaderSize + payload.size();
    if (!is_valid_size(size)) return false;
    std::vector<std::uint8_t> frame(size);
    const auto header = encode_header(
        MessageHeader{static_cast<std::int32_t>(size), type, kThirdField, 0, kStateUnseeded});
    std::copy(header.begin(), header.end(), frame.begin());
    std::copy(payload.begin(), payload.end(),
              frame.begin() + static_cast<std::ptrdiff_t>(kMessageHeaderSize));
    return send(socket, frame);
}

void TcpServer::tick() {
    accept_pending();
    std::size_t index = 0;
    while (index < connections_.size()) {
        if (service(connections_[index])) ++index;
        else remove_connection(index);  // Service the peer moved into this slot next.
    }
}

}  // namespace sps
