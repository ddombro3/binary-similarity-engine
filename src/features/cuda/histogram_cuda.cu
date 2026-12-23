#include "histogram_cuda.hpp"

#include <cuda_runtime.h>

namespace {

constexpr unsigned int bin_count{256};
constexpr unsigned int block_size{256};
constexpr std::size_t max_input_size{64 * 1024 * 1024};

__global__ void histogram_kernel(const unsigned char* data, std::size_t size, unsigned int* counts) {
    __shared__ unsigned int local_histogram[bin_count];

    local_histogram[threadIdx.x] = 0;

    __syncthreads();

    const auto index = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
    const auto stride = static_cast<std::size_t>(blockDim.x) * gridDim.x;

    for (auto i{index}; i < size; i += stride) {
        atomicAdd(&local_histogram[data[i]], 1u);
    }

    __syncthreads();

    atomicAdd(&counts[threadIdx.x], local_histogram[threadIdx.x]);
}

}

extern "C" bool bsim_cuda_histogram(const unsigned char* data, std::size_t size, unsigned int* counts) noexcept {
    if (data == nullptr || counts == nullptr || size == 0 || size > max_input_size) {
        return false;
    }

    unsigned char* device_data{nullptr};
    unsigned int* device_counts{nullptr};

    constexpr auto histogram_size = bin_count * sizeof(unsigned int);

    if (cudaMalloc(&device_data, size) != cudaSuccess) {
        return false;
    }

    if (cudaMalloc(&device_counts, histogram_size) != cudaSuccess) {
        cudaFree(device_data);
        return false;
    }

    bool success{false};

    if (cudaMemcpy(device_data, data, size, cudaMemcpyHostToDevice) == cudaSuccess &&
        cudaMemset(device_counts, 0, histogram_size) == cudaSuccess) {

        const auto requested_blocks = (size + block_size - 1) / block_size;
        const auto blocks = static_cast<unsigned int>(requested_blocks > 256 ? 256 : requested_blocks);

        histogram_kernel<<<blocks, block_size>>>(device_data, size, device_counts);

        if (cudaGetLastError() == cudaSuccess) {
            success = cudaMemcpy(counts, device_counts, histogram_size, cudaMemcpyDeviceToHost) == cudaSuccess;
        }
    }

    cudaFree(device_counts);
    cudaFree(device_data);

    return success;
}