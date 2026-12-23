#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <span>

namespace bsim {

[[nodiscard]] std::array<double, 256> calculate_byte_histogram(std::span<const std::byte> bytes) noexcept;

[[nodiscard]] std::optional<std::array<double, 256>> try_calculate_byte_histogram_cuda(std::span<const std::byte> bytes) noexcept;

} // namespace bsim