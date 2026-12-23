#pragma once

#include <bsim/core/ring_buffer.hpp>

#include <condition_variable>
#include <cstddef>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

namespace bsim {

class ThreadPool {
public:
    explicit ThreadPool(std::size_t worker_count, std::size_t queue_capacity = 256);
    ~ThreadPool();

    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    template <typename Function>
    [[nodiscard]] auto submit(Function&& function) -> std::future<std::invoke_result_t<Function>>;

    [[nodiscard]] std::size_t worker_count() const noexcept;

private:
    void worker_loop();

    RingBuffer<std::function<void()>> tasks_;

    std::mutex mutex_;
    std::condition_variable not_empty_;
    std::condition_variable not_full_;

    bool stopping_{false};

    std::vector<std::jthread> workers_;
};

template <typename Function>
auto ThreadPool::submit(Function&& function) -> std::future<std::invoke_result_t<Function>> {
    using Result = std::invoke_result_t<Function>;

    auto task = std::make_shared<std::packaged_task<Result()>>(std::forward<Function>(function));
    auto future = task->get_future();

    {
        std::unique_lock lock{mutex_};

        not_full_.wait(lock, [this] {
            return stopping_ || !tasks_.full();
        });

        if (stopping_) {
            throw std::runtime_error{"cannot submit task to stopped ThreadPool"};
        }

        tasks_.push([task] {
            (*task)();
        });
    }

    not_empty_.notify_one();

    return future;
}

} //namespace bsim // hyperthreading benchmark?