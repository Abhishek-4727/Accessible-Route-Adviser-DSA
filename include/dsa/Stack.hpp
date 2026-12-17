#pragma once

#include <cstddef>
#include <stdexcept>
#include <utility>
#include <vector>

namespace dsa {

/**
 * Custom LIFO Stack implemented from scratch (no std::stack).
 * Amortized O(1) push, O(1) pop and top.
 */
template <typename T>
class Stack {
public:
    void push(const T& item) { data_.push_back(item); }
    void push(T&& item) { data_.push_back(std::move(item)); }

    T pop() {
        if (data_.empty()) {
            throw std::out_of_range("Stack underflow");
        }
        T val = std::move(data_.back());
        data_.pop_back();
        return val;
    }

    const T& top() const {
        if (data_.empty()) {
            throw std::out_of_range("Stack is empty");
        }
        return data_.back();
    }

    T& top() {
        if (data_.empty()) {
            throw std::out_of_range("Stack is empty");
        }
        return data_.back();
    }

    bool empty() const { return data_.empty(); }
    std::size_t size() const { return data_.size(); }
    void clear() { data_.clear(); }

    /** Returns items from bottom to top for visualization. */
    const std::vector<T>& snapshot() const { return data_; }

private:
    std::vector<T> data_;
};

} // namespace dsa
