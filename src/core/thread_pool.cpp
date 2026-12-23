#include <bsim/core/thread_pool.hpp>

namespace bsim {

ThreadPool::ThreadPool(std::size_t worker_count, std::size_t queue_capacity) : tasks_(queue_capacity) {
    if (worker_count == 0) {
        throw std::invalid_argument{"ThreadPool reuires at least one worker"};
    }

    workers_.reserve(worker_count);

    try {
        for (auto i{0uz}; i < worker_count; ++i) {
            workers_.emplace_back([this] {
                worker_loop();              // n = worker_count, this is essentially saying this->worker_loop() n times. hpp has worker_ of type jthread. emplace constructs directly in container
            });
        }
    } catch (...) { //ellipsis expection handler
        {
            std::lock_guard lock{mutex_};
            stopping_ = true;
        }

        not_empty_.notify_all();
        not_full_.notify_all();

        workers_.clear();

        throw;
    }
}

ThreadPool::~ThreadPool() {
    {
        std::lock_guard lock{mutex_};
        stopping_ = true;
    }

    not_empty_.notify_all();
    not_full_.notify_all();

    workers_.clear();
}

std::size_t ThreadPool::worker_count() const noexcept {
    return workers_.size();
}

void ThreadPool::worker_loop() {
    while (true) {
        std::function<void()> task;

        {
            std::unique_lock lock{mutex_};

            not_empty_.wait(lock, [this] {
                return stopping_ || !tasks_.empty();
            });

            if (stopping_ && tasks_.empty()) {
                return;
            }

            task = tasks_.pop();
        }

        not_full_.notify_one();

        task(); //unique_ptr unlocks after it leaves scope, execute the task, multiple can run in parallel
    }
}

} // namespace bsim