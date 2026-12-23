#pragma once

#include <cstddef>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace bsim {

template <typename T>
class RingBuffer {
public:
    explicit RingBuffer(std::size_t capacity) : buffer_(capacity) {
        if (capacity == 0) {
            throw std::invalid_argument("Ring buffer capacity must be a value greater than 0");
        }
    }

    RingBuffer(const RingBuffer&) = delete;
    RingBuffer& operator=(const RingBuffer&) = delete;

    void push(T value) {
        if (full()) {
            throw std::overflow_error("Rng buffer is full");
        }

        buffer_[tail_].emplace(std::move(value));

        tail_ = (tail_ + 1) % capacity();
        ++size_;
    }

    [[nodiscard]] T pop() {
        if (empty()) {
            throw std::underflow_error("Ring buffer is empty");
        }

        T value = std::move(*buffer_[head_]);

        buffer_[head_].reset();

        head_ = (head_ + 1) % capacity();
        --size_;

        return value;
    }

    [[nodiscard]] bool empty() const noexcept {
        return size_ == 0;
    }

    [[nodiscard]] bool full() const noexcept {
        return size_ == capacity();
    }

    [[nodiscard]] std::size_t size() const noexcept {
        return size_;
    }

    [[nodiscard]] std::size_t capacity() const noexcept {
        return buffer_.size();
    }

private:
    std::vector<std::optional<T>> buffer_;

    std::size_t head_{0};
    std::size_t tail_{0};
    std::size_t size_{0};
};

} //namespace bsim