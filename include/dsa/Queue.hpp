#pragma once

#include <cstddef>
#include <stdexcept>
#include <utility>
#include <vector>

namespace dsa {

/**
 * Custom FIFO Queue implemented from scratch with a singly-linked list
 * (no std::queue). O(1) enqueue, O(1) dequeue.
 */
template <typename T>
class Queue {
private:
    struct Node {
        T value;
        Node* next;
        explicit Node(const T& v) : value(v), next(nullptr) {}
        explicit Node(T&& v) : value(std::move(v)), next(nullptr) {}
    };

public:
    Queue() : head_(nullptr), tail_(nullptr), count_(0) {}

    ~Queue() { clear(); }

    Queue(const Queue& other) : head_(nullptr), tail_(nullptr), count_(0) {
        for (Node* cur = other.head_; cur != nullptr; cur = cur->next) {
            enqueue(cur->value);
        }
    }

    Queue& operator=(const Queue& other) {
        if (this == &other) return *this;
        clear();
        for (Node* cur = other.head_; cur != nullptr; cur = cur->next) {
            enqueue(cur->value);
        }
        return *this;
    }

    Queue(Queue&& other) noexcept
        : head_(other.head_), tail_(other.tail_), count_(other.count_) {
        other.head_ = nullptr;
        other.tail_ = nullptr;
        other.count_ = 0;
    }

    Queue& operator=(Queue&& other) noexcept {
        if (this == &other) return *this;
        clear();
        head_ = other.head_;
        tail_ = other.tail_;
        count_ = other.count_;
        other.head_ = nullptr;
        other.tail_ = nullptr;
        other.count_ = 0;
        return *this;
    }

    void enqueue(const T& item) {
        Node* node = new Node(item);
        if (!tail_) {
            head_ = tail_ = node;
        } else {
            tail_->next = node;
            tail_ = node;
        }
        ++count_;
    }

    void enqueue(T&& item) {
        Node* node = new Node(std::move(item));
        if (!tail_) {
            head_ = tail_ = node;
        } else {
            tail_->next = node;
            tail_ = node;
        }
        ++count_;
    }

    T dequeue() {
        if (!head_) {
            throw std::out_of_range("Queue underflow");
        }
        Node* old = head_;
        T val = std::move(old->value);
        head_ = head_->next;
        if (!head_) tail_ = nullptr;
        delete old;
        --count_;
        return val;
    }

    const T& front() const {
        if (!head_) {
            throw std::out_of_range("Queue is empty");
        }
        return head_->value;
    }

    bool empty() const { return count_ == 0; }
    std::size_t size() const { return count_; }

    void clear() {
        while (head_) {
            Node* nxt = head_->next;
            delete head_;
            head_ = nxt;
        }
        tail_ = nullptr;
        count_ = 0;
    }

    /** Returns items from front to back for visualization. */
    std::vector<T> snapshot() const {
        std::vector<T> out;
        out.reserve(count_);
        for (Node* cur = head_; cur != nullptr; cur = cur->next) {
            out.push_back(cur->value);
        }
        return out;
    }

private:
    Node* head_;
    Node* tail_;
    std::size_t count_;
};

} // namespace dsa
