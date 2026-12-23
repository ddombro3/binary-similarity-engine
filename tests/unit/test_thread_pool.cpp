#include <bsim/core/thread_pool.hpp>

#include <array>
#include <atomic>
#include <cassert>
#include <chrono>
#include <cstddef>
#include <future>
#include <iostream>
#include <stdexcept>

void test_worker_count() {
    bsim::ThreadPool pool{4};

    assert(pool.worker_count() == 4);
}

void test_submit_returns_value() {
    bsim::ThreadPool pool{2};

    auto future = pool.submit([] {
        return 42;
    });

    assert(future.get() == 42);
}

void test_multiple_tasks() {
    bsim::ThreadPool pool{4};

    std::array<std::future<int>, 8> futures;

    for (std::size_t i = 0; i < futures.size(); ++i) {
        futures[i] = pool.submit([i] {
            return static_cast<int>(i * i);
        });
    }

    for (std::size_t i = 0; i < futures.size(); ++i) {
        assert(futures[i].get() == static_cast<int>(i * i));
    }
}

void test_void_tasks() {
    bsim::ThreadPool pool{4};

    std::atomic<int> counter{0};
    std::array<std::future<void>, 8> futures;

    for (auto& future : futures) {
        future = pool.submit([&counter] {
            ++counter;
        });
    }

    for (auto& future : futures) {
        future.get();
    }

    assert(counter == 8);
}

void test_zero_workers_rejected() {
    bool threw = false;

    try {
        bsim::ThreadPool pool{0};
    } catch (const std::invalid_argument&) {
        threw = true;
    }

    assert(threw);
}

void test_zero_capacity_rejected() {
    bool threw = false;

    try {
        bsim::ThreadPool pool{4, 0};
    } catch (const std::invalid_argument&) {
        threw = true;
    }

    assert(threw);
}

void test_bounded_queue() {
    bsim::ThreadPool pool{2, 4};

    std::atomic<int> counter{0};
    std::array<std::future<void>, 100> futures;

    for (auto& future : futures) {
        future = pool.submit([&counter] {
            ++counter;
        });
    }

    for (auto& future : futures) {
        future.get();
    }

    assert(counter == 100);
}

void test_producer_backpressure() {
    bsim::ThreadPool pool{1, 1};

    std::promise<void> worker_started;
    std::promise<void> release_worker;

    auto release_signal = release_worker.get_future().share();

    auto first_task = pool.submit([&worker_started, release_signal] {
        worker_started.set_value();
        release_signal.wait();
        return 10;
    });

    worker_started.get_future().wait();

    auto second_task = pool.submit([] {
        return 20;
    });

    std::promise<void> producer_started;
    auto producer_signal = producer_started.get_future();

    auto producer = std::async(std::launch::async, [&pool, &producer_started] {
        producer_started.set_value();

        return pool.submit([] {
            return 30;
        });
    });

    producer_signal.wait();

    const auto status = producer.wait_for(std::chrono::milliseconds{100});

    release_worker.set_value();

    auto third_task = producer.get();

    const auto first_result = first_task.get();
    const auto second_result = second_task.get();
    const auto third_result = third_task.get();

    assert(status == std::future_status::timeout);
    assert(first_result == 10);
    assert(second_result == 20);
    assert(third_result == 30);
}

void test_concurrent_submission() {
    bsim::ThreadPool pool{4, 8};

    std::atomic<int> counter{0};
    std::array<std::future<void>, 4> producers;

    for (auto& producer : producers) {
        producer = std::async(std::launch::async, [&pool, &counter] {
            std::array<std::future<void>, 100> futures;

            for (auto& future : futures) {
                future = pool.submit([&counter] {
                    ++counter;
                });
            }

            for (auto& future : futures) {
                future.get();
            }
        });
    }

    for (auto& producer : producers) {
        producer.get();
    }

    assert(counter == 400);
}

void test_task_exception() {
    bsim::ThreadPool pool{2, 4};

    auto future = pool.submit([]() -> int {
        throw std::runtime_error{"Task failed"};
    });

    bool threw = false;

    try {
        static_cast<void>(future.get());
    } catch (const std::runtime_error&) {
        threw = true;
    }

    assert(threw);

    auto next_task = pool.submit([] {
        return 42;
    });

    assert(next_task.get() == 42);
}

void test_shutdown_with_pending_tasks() {
    std::atomic<int> counter{0};
    std::array<std::future<void>, 32> futures;

    {
        bsim::ThreadPool pool{2, 32};

        for (auto& future : futures) {
            future = pool.submit([&counter] {
                ++counter;
            });
        }
    }

    assert(counter == 32);

    for (auto& future : futures) {
        assert(future.wait_for(std::chrono::seconds{0}) == std::future_status::ready);
        future.get();
    }
}

int main() {
    test_worker_count();
    test_submit_returns_value();
    test_multiple_tasks();
    test_void_tasks();
    test_zero_workers_rejected();

    test_zero_capacity_rejected();
    test_bounded_queue();
    test_producer_backpressure();
    test_concurrent_submission();
    test_task_exception();
    test_shutdown_with_pending_tasks();

    std::cout << "ThreadPool tests passed\n";

    return 0;
}