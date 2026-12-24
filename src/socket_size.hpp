#pragma once

#include <algorithm>
#include <cstddef>
#include <limits>

namespace sps::detail {

// Winsock takes signed int lengths. Bound TCP requests on POSIX the same way.
inline constexpr auto kSocketIntMax = static_cast<std::size_t>((std::numeric_limits<int>::max)());

constexpr int socket_int_size(std::size_t size) noexcept {
    return static_cast<int>((std::min)(size, kSocketIntMax));
}

static_assert(socket_int_size(0) == 0 && socket_int_size(42) == 42);
static_assert(socket_int_size(kSocketIntMax) == (std::numeric_limits<int>::max)());
static_assert(socket_int_size(kSocketIntMax + 1) == (std::numeric_limits<int>::max)());

}  // namespace sps::detail
