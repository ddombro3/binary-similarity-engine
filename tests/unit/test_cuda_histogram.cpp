#include <bsim/features/byte_histogram.hpp>

#include <cmath>
#include <iostream>
#include <vector>

int main() {
    std::vector<std::byte> bytes(1'048'579, std::byte{0x41});

    for (auto i{0uz}; i < bytes.size(); i += 3) {
        bytes[i] = static_cast<std::byte>(i % 256);
    }

    const auto cpu = bsim::calculate_byte_histogram(bytes);
    const auto gpu = bsim::try_calculate_byte_histogram_cuda(bytes);

    if (!gpu.has_value()) {
        std::cerr << "CUDA histogram computation failed.\n";
        return 1;
    }

    for (auto i{0uz}; i < cpu.size(); ++i) {
        if (std::abs(cpu[i] - (*gpu)[i]) > 1e-12) {
            std::cerr << "Histogram mismatch at index " << i << '\n';
            return 1;
        }
    }

    std::cout << "CPU and CUDA histograms match.\n";

    return 0;
}