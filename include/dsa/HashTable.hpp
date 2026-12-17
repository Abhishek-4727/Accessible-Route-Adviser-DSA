#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace dsa {

template <typename K>
struct DefaultHash {
    std::size_t operator()(const K& key) const;
};

template <>
struct DefaultHash<std::string> {
    std::size_t operator()(const std::string& s) const {
        // FNV-1a 64-bit hash
        std::uint64_t hash = 14695981039346656037ULL;
        for (unsigned char c : s) {
            hash ^= static_cast<std::uint64_t>(c);
            hash *= 1099511628211ULL;
        }
        return static_cast<std::size_t>(hash);
    }
};

template <>
struct DefaultHash<int> {
    std::size_t operator()(int x) const {
        std::uint64_t z = static_cast<std::uint64_t>(static_cast<std::uint32_t>(x));
        z = (z ^ (z >> 16)) * 0x45d9f3bULL;
        z = (z ^ (z >> 16)) * 0x45d9f3bULL;
        z = z ^ (z >> 16);
        return static_cast<std::size_t>(z);
    }
};

/**
 * Custom Hash Table using separate chaining (no STL map/unordered_map).
 * Average O(1) insert, lookup, and erase.
 */
template <typename K, typename V, typename Hash = DefaultHash<K>>
class HashTable {
public:
    struct Entry {
        K key;
        V value;
        Entry* next;
        Entry(const K& k, const V& v, Entry* n = nullptr) : key(k), value(v), next(n) {}
        Entry(K&& k, V&& v, Entry* n = nullptr) : key(std::move(k)), value(std::move(v)), next(n) {}
    };

    explicit HashTable(std::size_t initialCapacity = 32)
        : buckets_(initialCapacity > 0 ? initialCapacity : 32, nullptr), count_(0) {}

    ~HashTable() { clear(); }

    HashTable(const HashTable& other)
        : buckets_(other.buckets_.size(), nullptr), count_(0) {
        for (std::size_t i = 0; i < other.buckets_.size(); ++i) {
            Entry* curr = other.buckets_[i];
            while (curr) {
                put(curr->key, curr->value);
                curr = curr->next;
            }
        }
    }

    HashTable& operator=(const HashTable& other) {
        if (this == &other) return *this;
        clear();
        buckets_.assign(other.buckets_.size(), nullptr);
        for (std::size_t i = 0; i < other.buckets_.size(); ++i) {
            Entry* curr = other.buckets_[i];
            while (curr) {
                put(curr->key, curr->value);
                curr = curr->next;
            }
        }
        return *this;
    }

    HashTable(HashTable&& other) noexcept
        : buckets_(std::move(other.buckets_)), count_(other.count_) {
        other.count_ = 0;
    }

    HashTable& operator=(HashTable&& other) noexcept {
        if (this == &other) return *this;
        clear();
        buckets_ = std::move(other.buckets_);
        count_ = other.count_;
        other.count_ = 0;
        return *this;
    }

    void put(const K& key, const V& value) {
        if (loadFactor() > 0.75) {
            rehash(buckets_.size() * 2);
        }
        std::size_t idx = bucketIndex(key, buckets_.size());
        Entry* curr = buckets_[idx];
        while (curr) {
            if (curr->key == key) {
                curr->value = value;
                return;
            }
            curr = curr->next;
        }
        buckets_[idx] = new Entry(key, value, buckets_[idx]);
        ++count_;
    }

    bool contains(const K& key) const {
        return get(key) != nullptr;
    }

    V* get(const K& key) {
        if (buckets_.empty()) return nullptr;
        std::size_t idx = bucketIndex(key, buckets_.size());
        Entry* curr = buckets_[idx];
        while (curr) {
            if (curr->key == key) return &curr->value;
            curr = curr->next;
        }
        return nullptr;
    }

    const V* get(const K& key) const {
        if (buckets_.empty()) return nullptr;
        std::size_t idx = bucketIndex(key, buckets_.size());
        Entry* curr = buckets_[idx];
        while (curr) {
            if (curr->key == key) return &curr->value;
            curr = curr->next;
        }
        return nullptr;
    }

    V getOrDefault(const K& key, const V& defaultValue) const {
        const V* ptr = get(key);
        return ptr ? *ptr : defaultValue;
    }

    bool remove(const K& key) {
        if (buckets_.empty()) return false;
        std::size_t idx = bucketIndex(key, buckets_.size());
        Entry* curr = buckets_[idx];
        Entry* prev = nullptr;
        while (curr) {
            if (curr->key == key) {
                if (prev) prev->next = curr->next;
                else buckets_[idx] = curr->next;
                delete curr;
                --count_;
                return true;
            }
            prev = curr;
            curr = curr->next;
        }
        return false;
    }

    void clear() {
        for (std::size_t i = 0; i < buckets_.size(); ++i) {
            Entry* curr = buckets_[i];
            while (curr) {
                Entry* nxt = curr->next;
                delete curr;
                curr = nxt;
            }
            buckets_[i] = nullptr;
        }
        count_ = 0;
    }

    std::size_t size() const { return count_; }
    bool empty() const { return count_ == 0; }
    std::size_t bucketCount() const { return buckets_.size(); }

    std::vector<K> keys() const {
        std::vector<K> out;
        out.reserve(count_);
        for (std::size_t i = 0; i < buckets_.size(); ++i) {
            Entry* curr = buckets_[i];
            while (curr) {
                out.push_back(curr->key);
                curr = curr->next;
            }
        }
        return out;
    }

    template <typename Fn>
    void forEach(Fn&& fn) const {
        for (std::size_t i = 0; i < buckets_.size(); ++i) {
            Entry* curr = buckets_[i];
            while (curr) {
                fn(curr->key, curr->value);
                curr = curr->next;
            }
        }
    }

private:
    std::vector<Entry*> buckets_;
    std::size_t count_;
    Hash hasher_;

    double loadFactor() const {
        return buckets_.empty() ? 1.0 : static_cast<double>(count_) / static_cast<double>(buckets_.size());
    }

    std::size_t bucketIndex(const K& key, std::size_t numBuckets) const {
        return hasher_(key) % numBuckets;
    }

    void rehash(std::size_t newCapacity) {
        if (newCapacity < 8) newCapacity = 8;
        std::vector<Entry*> newBuckets(newCapacity, nullptr);
        for (std::size_t i = 0; i < buckets_.size(); ++i) {
            Entry* curr = buckets_[i];
            while (curr) {
                Entry* nxt = curr->next;
                std::size_t idx = bucketIndex(curr->key, newCapacity);
                curr->next = newBuckets[idx];
                newBuckets[idx] = curr;
                curr = nxt;
            }
        }
        buckets_ = std::move(newBuckets);
    }
};

} // namespace dsa
