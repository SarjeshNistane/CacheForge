#pragma once

#include <concepts>
#include <cstddef>
#include <functional>
#include <optional>

namespace cacheforge {

/// Concept for keys usable in hash-based storage and eviction policies.
template <typename K>
concept HashableKey = std::equality_comparable<K> && requires(const K& key) {
    { std::hash<K>{}(key) } -> std::convertible_to<std::size_t>;
};

/// Concept for cacheable value types (supports move-only types like std::unique_ptr).
template <typename V>
concept MovableValue = std::movable<V>;

/// Concept for O(1) eviction policies (e.g., LRU, LFU).
template <typename P, typename K>
concept EvictionPolicy =
    HashableKey<K> && requires(P& policy, const P& const_policy, const K& key) {
        { policy.on_insert(key) };
        { policy.on_access(key) };
        { policy.on_erase(key) };
        { const_policy.evict_candidate() } -> std::same_as<std::optional<K>>;
        { policy.clear() };
    };

/// Concept for entry weight estimators (defaults to entry count = 1).
template <typename W, typename K, typename V>
concept WeightEstimator = requires(const W& estimator, const K& key, const V& value) {
    { estimator(key, value) } -> std::convertible_to<std::size_t>;
};

/// Concept for monotonic/testable clocks compatible with std::chrono::steady_clock.
template <typename C>
concept ClockLike = requires {
    typename C::duration;
    typename C::time_point;
    { C::now() } -> std::same_as<typename C::time_point>;
};

}  // namespace cacheforge
