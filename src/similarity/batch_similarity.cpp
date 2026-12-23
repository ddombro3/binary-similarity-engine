#include <bsim/similarity/batch_similarity.hpp>

#include <bsim/core/thread_pool.hpp>
#include <bsim/similarity/similarity_engine.hpp>

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <future>
#include <stdexcept>
#include <vector>

namespace bsim {

std::vector<PairwiseSimilarity> compare_batch(const std::vector<BinaryImage>& images, std::size_t worker_count) {
    if (worker_count == 0) {
        throw std::invalid_argument{"ThreadPool requires at least one worker"};
    }

    if (images.size() < 2) {
        return {};
    }

    const std::size_t image_count = images.size();

    std::vector<PairwiseSimilarity> results;
    std::vector<std::size_t> row_offsets;

    row_offsets.reserve(image_count);
    row_offsets.push_back(0);

    for (std::size_t i = 1; i < image_count; ++i) {
        const std::size_t row_size = image_count - i;

        if (row_size > results.max_size() - row_offsets.back()) {
            throw std::length_error{"Too many pairwise comparisons"};
        }

        row_offsets.push_back(row_offsets.back() + row_size);
    }

    const std::size_t pair_count = row_offsets.back();

    results.resize(pair_count);

    const std::size_t active_workers = std::min(worker_count, pair_count);

    constexpr std::size_t max_chunk_size{64};

    const std::size_t chunk_size = std::clamp(pair_count / active_workers / 4, std::size_t{1}, max_chunk_size);
    const std::size_t chunk_count = 1 + (pair_count - 1) / chunk_size;

    std::atomic<std::size_t> next_chunk{0};

    ThreadPool pool{active_workers};

    std::vector<std::future<void>> futures;
    futures.reserve(active_workers);

    for (std::size_t worker = 0; worker < active_workers; ++worker) {
        futures.push_back(pool.submit([&] {
            while (true) {
                const std::size_t chunk = next_chunk.fetch_add(1, std::memory_order_relaxed);

                if (chunk >= chunk_count) {
                    return;
                }

                const std::size_t begin = chunk * chunk_size;
                const std::size_t end = begin + std::min(chunk_size, pair_count - begin);

                const auto row = std::upper_bound(row_offsets.begin(), row_offsets.end(), begin);

                auto i = static_cast<std::size_t>(row - row_offsets.begin() - 1);
                std::size_t j = i + 1 + (begin - row_offsets[i]);

                for (std::size_t index = begin; index < end; ++index) {
                    results[index] = PairwiseSimilarity{
                        i,
                        j,
                        compare_binary_images(images[i], images[j])
                    };

                    ++j;

                    if (j == image_count) {
                        ++i;
                        j = i + 1;
                    }
                }
            }
        }));
    }

    for (auto& future : futures) {
        future.get();
    }

    return results;
}

} // namespace bsim