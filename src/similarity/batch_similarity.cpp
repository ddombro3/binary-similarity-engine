#include <bsim/similarity/batch_similarity.hpp>

#include <bsim/core/thread_pool.hpp>
#include <bsim/similarity/similarity_engine.hpp>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <future>
#include <limits>
#include <optional>
#include <stdexcept>
#include <vector>

namespace bsim {

namespace {

bool better_result(const PairwiseSimilarity& lhs, const PairwiseSimilarity& rhs) noexcept {
    const double lhs_score = lhs.similarity.combined_score;
    const double rhs_score = rhs.similarity.combined_score;

    if (std::isnan(lhs_score) != std::isnan(rhs_score)) {
        return !std::isnan(lhs_score);
    }

    if (lhs_score > rhs_score) {
        return true;
    }

    if (lhs_score < rhs_score) {
        return false;
    }

    if (lhs.lhs_index != rhs.lhs_index) {
        return lhs.lhs_index < rhs.lhs_index;
    }

    return lhs.rhs_index < rhs.rhs_index;
}

void retain_top_k(std::vector<PairwiseSimilarity>& heap, const PairwiseSimilarity& candidate, std::size_t limit) {
    if (heap.size() < limit) {
        heap.push_back(candidate);
        std::push_heap(heap.begin(), heap.end(), better_result);
    } else if (better_result(candidate, heap.front())) {
        std::pop_heap(heap.begin(), heap.end(), better_result);
        heap.back() = candidate;
        std::push_heap(heap.begin(), heap.end(), better_result);
    }
}

std::vector<PairwiseSimilarity> compare_batch_impl(const std::vector<BinaryImage>& images, std::size_t worker_count, std::optional<std::size_t> top_k) {
    if (worker_count == 0) {
        throw std::invalid_argument{"ThreadPool requires at least one worker"};
    }

    if (images.size() < 2 || (top_k && *top_k == 0)) {
        return {};
    }

    const std::size_t image_count = images.size();

    std::vector<PairwiseSimilarity> results;
    std::vector<std::size_t> row_offsets;

    row_offsets.reserve(image_count);
    row_offsets.push_back(0);

    for (std::size_t i = 1; i < image_count; ++i) {
        const std::size_t row_size = image_count - i;

        if (row_size > std::numeric_limits<std::size_t>::max() - row_offsets.back()) {
            throw std::length_error{"Too many pairwise comparisons"};
        }

        row_offsets.push_back(row_offsets.back() + row_size);
    }

    const std::size_t pair_count = row_offsets.back();
    const std::size_t limit = top_k ? std::min(*top_k, pair_count) : pair_count;
    const bool keep_all = limit == pair_count;

    if (limit > results.max_size()) {
        throw std::length_error{"Too many pairwise results"};
    }

    if (keep_all) {
        results.resize(pair_count);
    }

    const std::size_t active_workers = std::min(worker_count, pair_count);

    constexpr std::size_t max_chunk_size{64};

    const std::size_t chunk_size = std::clamp(pair_count / active_workers / 4, std::size_t{1}, max_chunk_size);
    const std::size_t chunk_count = 1 + (pair_count - 1) / chunk_size;

    std::vector<std::vector<NGram>> prepared_ngrams(image_count);
    std::vector<std::vector<PairwiseSimilarity>> local_heaps(keep_all ? 0 : active_workers);

    std::atomic<std::size_t> next_image{0};
    std::atomic<std::size_t> next_chunk{0};

    ThreadPool pool{active_workers};

    std::vector<std::future<void>> futures;
    futures.reserve(active_workers);

    const std::size_t preparation_workers = std::min(active_workers, image_count);

    for (std::size_t worker = 0; worker < preparation_workers; ++worker) {
        futures.push_back(pool.submit([&] {
            while (true) {
                const std::size_t index = next_image.fetch_add(1, std::memory_order_relaxed);

                if (index >= image_count) {
                    return;
                }

                prepared_ngrams[index] = prepare_unique_ngrams(images[index].features.ngrams);
            }
        }));
    }

    for (auto& future : futures) {
        future.get();
    }

    futures.clear();

    for (std::size_t worker = 0; worker < active_workers; ++worker) {
        futures.push_back(pool.submit([&, worker] {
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
                    const PairwiseSimilarity candidate{
                        i,
                        j,
                        compare_binary_images_prepared(
                            images[i],
                            images[j],
                            prepared_ngrams[i],
                            prepared_ngrams[j]
                        )
                    };

                    if (keep_all) {
                        results[index] = candidate;
                    } else {
                        retain_top_k(local_heaps[worker], candidate, limit);
                    }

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

    if (!keep_all) {
        results.reserve(limit);

        for (const auto& heap : local_heaps) {
            for (const auto& candidate : heap) {
                retain_top_k(results, candidate, limit);
            }
        }

        std::sort_heap(results.begin(), results.end(), better_result);
    } else if (top_k) {
        std::sort(results.begin(), results.end(), better_result);
    }

    return results;
}

} // namespace

std::vector<PairwiseSimilarity> compare_batch(const std::vector<BinaryImage>& images, std::size_t worker_count) {
    return compare_batch_impl(images, worker_count, std::nullopt);
}

std::vector<PairwiseSimilarity> compare_batch_top_k(const std::vector<BinaryImage>& images, std::size_t worker_count, std::size_t top_k) {
    return compare_batch_impl(images, worker_count, top_k);
}

} // namespace bsim