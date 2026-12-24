#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace sps::detail {

/// Returns the 16 digest bytes used by the frame checksum implementation.
std::array<std::uint8_t, 16> md5(std::span<const std::uint8_t> data) noexcept;

}  // namespace sps::detail
