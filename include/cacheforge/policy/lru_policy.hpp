#pragma once

#include <concepts>
#include <cstddef>
#include <functional>
#include <list>
#include <optional>
#include <unordered_map>

namespace cacheforge {

/**
 * @brief Least Recently Used (LRU) eviction policy with O(1) average-time operations.
 *
 * Data structure rationale for O(1) complexity:
 * - `order_` (`std::list<K>`): A doubly linked list ordered from Most Recently Used
 *   (front) to Least Recently Used (back). Moving an existing node to the front via
 *   `std::list::splice` only relinks 4 pointers in-place with zero heap allocations,
 *   and `std::list` iterators remain valid across all splices and erasures of other nodes.
 * - `index_` (`std::unordered_map<K, iterator>`): Maps each key directly to its
 *   `std::list<K>` node iterator for O(1) average-time lookup, insertion, and erasure.
 *
 * Space complexity: O(N) for N tracked keys (1 list node + 1 hash map entry per key).
 */
template <typename K>
    requires std::equality_comparable<K> && requires(const K& k) {
        { std::hash<K>{}(k) } -> std::convertible_to<std::size_t>;
    }
class LRUPolicy {
public:
    using key_type = K;

    LRUPolicy() = default;

    /**
     * @brief Record insertion of a key, placing it at the MRU position (front).
     * If the key is already tracked, promotes it to MRU instead of duplicating it.
     * Complexity: O(1) average.
     */
    void on_insert(const K& key) {
        if (auto it = index_.find(key); it != index_.end()) {
            if (it->second != order_.begin()) {
                order_.splice(order_.begin(), order_, it->second);
            }
            return;
        }
        order_.push_front(key);
        index_.emplace(key, order_.begin());
    }

    /**
     * @brief Record access to an existing key, moving it to the MRU position (front).
     * No-op if the key is not currently tracked.
     * Complexity: O(1) average (pointer relink via std::list::splice, no allocations).
     */
    void on_access(const K& key) {
        auto it = index_.find(key);
        if (it == index_.end()) {
            return;
        }
        if (it->second != order_.begin()) {
            order_.splice(order_.begin(), order_, it->second);
        }
    }

    /**
     * @brief Remove a key from the policy's tracking structures.
     * No-op if the key is not currently tracked.
     * Complexity: O(1) average.
     */
    void on_erase(const K& key) {
        auto it = index_.find(key);
        if (it == index_.end()) {
            return;
        }
        order_.erase(it->second);
        index_.erase(it);
    }

    /**
     * @brief Return the Least Recently Used key (back of the list) without removing it.
     * Returns std::nullopt if no keys are tracked.
     * Complexity: O(1) worst-case.
     */
    [[nodiscard]] std::optional<K> evict_candidate() const {
        if (order_.empty()) {
            return std::nullopt;
        }
        return order_.back();
    }

    /**
     * @brief Remove all tracked keys.
     * Complexity: O(N).
     */
    void clear() noexcept {
        order_.clear();
        index_.clear();
    }

    [[nodiscard]] std::size_t size() const noexcept { return index_.size(); }
    [[nodiscard]] bool empty() const noexcept { return index_.empty(); }
    [[nodiscard]] bool contains(const K& key) const { return index_.contains(key); }

private:
    std::list<K> order_;
    std::unordered_map<K, typename std::list<K>::iterator> index_;
};

}  // namespace cacheforge
