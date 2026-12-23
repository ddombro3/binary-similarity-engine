#pragma once

#include <cstddef>

extern "C" bool bsim_cuda_histogram(const unsigned char* data, std::size_t size, unsigned int* counts) noexcept;