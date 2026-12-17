#pragma once

#include <cstddef>
#include <functional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace dsa {

/**
 * Custom Binary Min-Heap implemented from scratch (no std::priority_queue).
 * Uses Compare(a, b) == true when a has higher priority (smaller) than b.
 * Push: O(log N), Pop: O(log N), Top: O(1).
 */
template <typename T, typename Compare = std::less<T>>
class MinHeap {
public:
    explicit MinHeap(Compare comp = Compare()) : comp_(std::move(comp)) {}

    void push(const T& item) {
        data_.push_back(item);
        siftUp(data_.size() - 1);
    }

    void push(T&& item) {
        data_.push_back(std::move(item));
        siftUp(data_.size() - 1);
    }

    T pop() {
        if (data_.empty()) {
            throw std::out_of_range("MinHeap is empty");
        }
        T topItem = std::move(data_[0]);
        if (data_.size() > 1) {
            data_[0] = std::move(data_.back());
            data_.pop_back();
            siftDown(0);
        } else {
            data_.pop_back();
        }
        return topItem;
    }

    const T& top() const {
        if (data_.empty()) {
            throw std::out_of_range("MinHeap is empty");
        }
        return data_[0];
    }

    bool empty() const { return data_.empty(); }
    std::size_t size() const { return data_.size(); }
    void clear() { data_.clear(); }

    /** Returns heap array snapshot for DS Visualizer. */
    const std::vector<T>& snapshot() const { return data_; }

private:
    std::vector<T> data_;
    Compare comp_;

    void siftUp(std::size_t idx) {
        while (idx > 0) {
            std::size_t parent = (idx - 1) / 2;
            if (comp_(data_[idx], data_[parent])) {
                std::swap(data_[idx], data_[parent]);
                idx = parent;
            } else {
                break;
            }
        }
    }

    void siftDown(std::size_t idx) {
        std::size_t n = data_.size();
        while (true) {
            std::size_t left = 2 * idx + 1;
            std::size_t right = 2 * idx + 2;
            std::size_t best = idx;

            if (left < n && comp_(data_[left], data_[best])) {
                best = left;
            }
            if (right < n && comp_(data_[right], data_[best])) {
                best = right;
            }
            if (best == idx) break;
            std::swap(data_[idx], data_[best]);
            idx = best;
        }
    }
};

} // namespace dsa
