#include <bsim/core/batch_analyzer.hpp>

#include <bsim/core/thread_pool.hpp>

#include <cstddef>
#include <deque>
#include <future>
#include <utility>

namespace bsim {

std::vector<std::expected<BinaryImage, std::error_code>> analyze_batch(const std::vector<std::filesystem::path>& paths,std::size_t worker_count) {
    
    ThreadPool pool{worker_count};

    const std::size_t max_in_flight = worker_count * 2;

    std::deque<std::future<std::expected<BinaryImage, std::error_code>>> futures;

    std::vector<std::expected<BinaryImage, std::error_code>> results;
    results.reserve(paths.size());

    for (const auto& path : paths) {
        if (futures.size() >= max_in_flight) {
            results.push_back(futures.front().get());
            futures.pop_front();
        }

        futures.push_back(pool.submit([path] {
            return analyze_binary(path);
        }));
    }

    while (!futures.empty()) {
        results.push_back(futures.front().get());
        futures.pop_front();
    }

    return results;
}

} // namespace bsim