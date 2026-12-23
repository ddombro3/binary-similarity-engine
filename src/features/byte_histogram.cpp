#include <bsim/features/byte_histogram.hpp>

#include <array>
#include <cstddef>

#ifdef BSIM_ENABLE_CUDA
#include "cuda/histogram_cuda.hpp"
#endif

namespace bsim {

std::array<double, 256> calculate_byte_histogram(std::span<const std::byte> bytes) noexcept {
    
    std::array<double, 256> histogram{};

    if (bytes.empty()) {
        return histogram;
    }

    for (const auto byte : bytes) {
        const auto index = static_cast<std::size_t>(byte);
        histogram[index] += 1.0;
    }

    const double size = static_cast<double>(bytes.size());

    for (auto& frequency : histogram) {
        frequency /= size;
    }

    return histogram;
}

std::optional<std::array<double, 256>> try_calculate_byte_histogram_cuda(std::span<const std::byte> bytes) noexcept {

#ifdef BSIM_ENABLE_CUDA

    std::array<double, 256> histogram{};
    std::array<unsigned int, 256> counts{};

    if (bytes.empty()) {
        return histogram;
    }

    const auto* data = reinterpret_cast<const unsigned char*>(bytes.data());

    if (!bsim_cuda_histogram(data, bytes.size(), counts.data())) {
        return std::nullopt;
    }

    const double size = static_cast<double>(bytes.size());

    for (auto i{0uz}; i < histogram.size(); ++i) {
        histogram[i] = static_cast<double>(counts[i]) / size;
    }

    return histogram;

#else

    static_cast<void>(bytes);
    return std::nullopt;

#endif

}

} // namespace bsim