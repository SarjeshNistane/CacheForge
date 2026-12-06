#pragma once

#include <concepts>
#include <cstddef>
#include <functional>
#include <limits>
#include <list>
#include <optional>
#include <unordered_map>

namespace cacheforge {

/**
 * @brief Least Frequently Used (LFU) eviction policy with LRU tie-breaking
 *        and O(1) average-time operations.
 *
 * Data structure rationale for O(1) complexity:
 * - `freq_buckets_` (`std::unordered_map<std::size_t, std::list<K>>`): Groups keys
 *   by access frequency. Each bucket is a doubly linked list ordered by recency
 *   (front = MRU, back = LRU), enabling O(1) tie-breaking eviction from `back()`
 *   and O(1) node promotion between buckets via `std::list::splice`.
 * - `key_meta_` (`std::unordered_map<K, NodeMeta>`): Stores each key's current
 *   frequency and list iterator for O(1) average-time lookup and removal.
 * - `min_freq_`: Tracks the smallest active frequency so `evict_candidate()` locates
 *   the victim bucket in O(1) without scanning all frequencies. On `on_access`, if the
 *   previous `min_freq_` bucket becomes empty, `min_freq_` advances by +1 in O(1).
 *
 * Space complexity: O(N) across `key_meta_` and `freq_buckets_` for N tracked keys.
 */
template <typename K>
    requires std::equality_comparable<K> && requires(const K& k) {
        { std::hash<K>{}(k) } -> std::convertible_to<std::size_t>;
    }
class LFUPolicy {
public:
    using key_type = K;

    LFUPolicy() = default;

    /**
     * @brief Record insertion of a key with initial frequency 1.
     * If the key is already tracked, behaves like `on_access(key)` to avoid duplicates.
     * Complexity: O(1) average.
     */
    void on_insert(const K& key) {
        if (key_meta_.contains(key)) {
            on_access(key);
            return;
        }
        min_freq_ = 1;
        auto& bucket = freq_buckets_[1];
        bucket.push_front(key);
        key_meta_.emplace(key, NodeMeta{1, bucket.begin()});
    }

    /**
     * @brief Increment a key's frequency and move it to the MRU front of the new bucket.
     * No-op if the key is not currently tracked.
     * Complexity: O(1) average (node transferred via std::list::splice with zero allocations).
     */
    void on_access(const K& key) {
        auto meta_it = key_meta_.find(key);
        if (meta_it == key_meta_.end()) {
            return;
        }

        const std::size_t old_freq = meta_it->second.freq;
        const std::size_t new_freq = old_freq + 1;

        auto old_bucket_it = freq_buckets_.find(old_freq);
        auto& new_bucket = freq_buckets_[new_freq];

        // Relink the existing list node into the front of the next frequency bucket.
        new_bucket.splice(new_bucket.begin(), old_bucket_it->second, meta_it->second.it);
        meta_it->second.freq = new_freq;

        if (old_bucket_it->second.empty()) {
            freq_buckets_.erase(old_bucket_it);
            if (min_freq_ == old_freq) {
                min_freq_ = new_freq;
            }
        }
    }

    /**
     * @brief Remove a key from the policy's tracking structures.
     * No-op if the key is not currently tracked.
     * Complexity: O(1) average (recomputes `min_freq_` only if the last key at
     * `min_freq_` is explicitly erased while higher-frequency keys remain).
     */
    void on_erase(const K& key) {
        auto meta_it = key_meta_.find(key);
        if (meta_it == key_meta_.end()) {
            return;
        }

        const std::size_t freq = meta_it->second.freq;
        auto bucket_it = freq_buckets_.find(freq);
        bucket_it->second.erase(meta_it->second.it);
        if (bucket_it->second.empty()) {
            freq_buckets_.erase(bucket_it);
        }
        key_meta_.erase(meta_it);

        if (key_meta_.empty()) {
            min_freq_ = 0;
        } else if (freq == min_freq_ && !freq_buckets_.contains(min_freq_)) {
            std::size_t next_min = std::numeric_limits<std::size_t>::max();
            for (const auto& [f, _] : freq_buckets_) {
                if (f < next_min) {
                    next_min = f;
                }
            }
            min_freq_ = next_min;
        }
    }

    /**
     * @brief Return the Least Frequently Used key (breaking ties by LRU, i.e., back of
     *        the `min_freq_` bucket) without removing it.
     * Returns std::nullopt if no keys are tracked.
     * Complexity: O(1) average.
     */
    [[nodiscard]] std::optional<K> evict_candidate() const {
        if (key_meta_.empty()) {
            return std::nullopt;
        }
        auto it = freq_buckets_.find(min_freq_);
        if (it == freq_buckets_.end() || it->second.empty()) {
            return std::nullopt;
        }
        return it->second.back();
    }

    /**
     * @brief Remove all tracked keys and reset `min_freq_`.
     * Complexity: O(N).
     */
    void clear() noexcept {
        freq_buckets_.clear();
        key_meta_.clear();
        min_freq_ = 0;
    }

    [[nodiscard]] std::size_t size() const noexcept { return key_meta_.size(); }
    [[nodiscard]] bool empty() const noexcept { return key_meta_.empty(); }
    [[nodiscard]] bool contains(const K& key) const { return key_meta_.contains(key); }
    [[nodiscard]] std::size_t min_frequency() const noexcept { return min_freq_; }

private:
    struct NodeMeta {
        std::size_t freq;
        typename std::list<K>::iterator it;
    };

    std::size_t min_freq_{0};
    std::unordered_map<std::size_t, std::list<K>> freq_buckets_;
    std::unordered_map<K, NodeMeta> key_meta_;
};

}  // namespace cacheforge
