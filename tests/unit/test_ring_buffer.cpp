#include <bsim/core/ring_buffer.hpp>

#include <cassert>
#include <functional>
#include <iostream>
#include <memory>
#include <stdexcept>

namespace {

void test_initial_state() {
    bsim::RingBuffer<int> buffer(4);

    assert(buffer.empty());
    assert(!buffer.full());
    assert(buffer.size() == 0);
    assert(buffer.capacity() == 4);
}

void test_push_pop() {
    bsim::RingBuffer<int> buffer(4);

    buffer.push(10);
    buffer.push(20);
    buffer.push(30);

    assert(buffer.size() == 3);

    const auto first = buffer.pop();
    const auto second = buffer.pop();
    const auto third = buffer.pop();

    assert(first == 10);
    assert(second == 20);
    assert(third == 30);

    assert(buffer.empty());
}

void test_full_buffer() {
    bsim::RingBuffer<int> buffer(3);

    buffer.push(10);
    buffer.push(20);
    buffer.push(30);

    assert(buffer.full());
    assert(buffer.size() == 3);
}

void test_wraparound() {
    bsim::RingBuffer<int> buffer(3);

    buffer.push(10);
    buffer.push(20);
    buffer.push(30);

    const auto first = buffer.pop();
    const auto second = buffer.pop();

    assert(first == 10);
    assert(second == 20);

    buffer.push(40);
    buffer.push(50);

    assert(buffer.full());

    const auto third = buffer.pop();
    const auto fourth = buffer.pop();
    const auto fifth = buffer.pop();

    assert(third == 30);
    assert(fourth == 40);
    assert(fifth == 50);

    assert(buffer.empty());
}

void test_overflow() {
    bsim::RingBuffer<int> buffer(1);

    buffer.push(10);

    bool exception_thrown{false};

    try {
        buffer.push(20);
    } catch (const std::overflow_error&) {
        exception_thrown = true;
    }

    assert(exception_thrown);
    assert(buffer.size() == 1);
}

void test_underflow() {
    bsim::RingBuffer<int> buffer(1);

    bool exception_thrown{false};

    try {
        static_cast<void>(buffer.pop());
    } catch (const std::underflow_error&) {
        exception_thrown = true;
    }

    assert(exception_thrown);
}

void test_invalid_capacity() {
    bool exception_thrown{false};

    try {
        bsim::RingBuffer<int> buffer(0);
    } catch (const std::invalid_argument&) {
        exception_thrown = true;
    }

    assert(exception_thrown);
}

void test_move_only_object() {
    bsim::RingBuffer<std::unique_ptr<int>> buffer(2);

    buffer.push(std::make_unique<int>(42));

    auto value = buffer.pop();

    assert(value != nullptr);
    assert(*value == 42);
    assert(buffer.empty());
}

void test_function_storage() {
    bsim::RingBuffer<std::function<void()>> buffer(3);

    int result{0};

    buffer.push([&result] {
        result += 10;
    });

    buffer.push([&result] {
        result *= 2;
    });

    auto first_task = buffer.pop();
    auto second_task = buffer.pop();

    first_task();
    second_task();

    assert(result == 20);
    assert(buffer.empty());
}

} // namespace

int main() {
    test_initial_state();
    test_push_pop();
    test_full_buffer();
    test_wraparound();
    test_overflow();
    test_underflow();
    test_invalid_capacity();
    test_move_only_object();
    test_function_storage();

    std::cout << "All ring buffer tests passed.\n";

    return 0;
}