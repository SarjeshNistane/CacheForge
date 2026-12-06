#pragma once

#include "cacheforge/capacity/capacity_manager.hpp"
#include "cacheforge/concepts.hpp"
#include "cacheforge/policy/lru_policy.hpp"
#include "cacheforge/stats/cache_stats.hpp"
#include "cacheforge/storage/kv_store.hpp"
#include "cacheforge/ttl/ttl_policy.hpp"
#include "cacheforge/types.hpp"

#include <chrono>
#include <cstddef>
#include <mutex>
#include <optional>
#include <utility>
#include <vector>

namespace cacheforge {

/**
 * @brief Single-shard thread-safe cache coordinator.
 *
 * Coordinates KeyValueStore, EvictionPolicy, TTLPolicy, CapacityManager, and CacheStats
 * under a per-shard std::mutex.
 *
 * Concurrency note: An exclusive std::mutex is used rather than std::shared_mutex
 * because both LRU and LFU policies mutate recency/frequency metadata on every `get()`,
 * and lazy TTL expiration may erase expired entries during reads. Aligned to 64 bytes
 * to prevent false sharing when multiple shards are accessed concurrently on different cores.
 */
template <
    HashableKey K,
    MovableValue V,
    EvictionPolicy<K> Policy = LRUPolicy<K>,
    WeightEstimator<K, V> WeightEst = EntryCountEstimator,
    ClockLike Clock = std::chrono::steady_clock>
class alignas(64) CacheShard {
public:
    using KeyType = K;
    using ValueType = V;
    using PolicyType = Policy;
    using WeightEstimatorType = WeightEst;
    using ClockType = Clock;
    using DurationType = typename Clock::duration;
    using TimePointType = typename Clock::time_point;

    explicit CacheShard(
        std::size_t capacity,
        std::optional<DurationType> default_ttl = std::nullopt,
        WeightEst estimator = WeightEst{})
        : capacity_(capacity),
          default_ttl_(default_ttl),
          weight_estimator_(std::move(estimator)) {}

    CacheShard(const CacheShard&) = delete;
    CacheShard& operator=(const CacheShard&) = delete;
    CacheShard(CacheShard&&) = delete;
    CacheShard& operator=(CacheShard&&) = delete;

    /**
     * @brief Retrieve a value by key, performing lazy expiration and updating policy recency/frequency.
     */
    [[nodiscard]] std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto* entry = store_.find(key);
        if (entry == nullptr) {
            stats_.record_miss();
            return std::nullopt;
        }

        if (TTLPolicy<Clock>::is_expired(entry->expires_at)) {
            capacity_.on_remove(entry->weight);
            policy_.on_erase(key);
            store_.erase(key);
            stats_.record_expiration();
            stats_.record_miss();
            return std::nullopt;
        }

        policy_.on_access(key);
        stats_.record_hit();
        return entry->value;
    }

    /**
     * @brief Remove a key and return ownership of its value.
     *
     * Unlike get(), this operation supports move-only values such as
     * std::unique_ptr. Expired and missing keys do not return a value.
     */
    [[nodiscard]] std::optional<V> take(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto* entry = store_.find(key);
        if (entry == nullptr) {
            stats_.record_miss();
            return std::nullopt;
        }

        if (TTLPolicy<Clock>::is_expired(entry->expires_at)) {
            capacity_.on_remove(entry->weight);
            policy_.on_erase(key);
            store_.erase(key);
            stats_.record_expiration();
            stats_.record_miss();
            return std::nullopt;
        }

        V value = std::move(entry->value);
        capacity_.on_remove(entry->weight);
        policy_.on_erase(key);
        store_.erase(key);
        stats_.record_hit();
        return std::optional<V>{std::move(value)};
    }

    /**
     * @brief Insert or update an entry with an optional per-entry TTL.
     * Evicts entries according to Policy if capacity would be exceeded.
     * @return true if stored, false if the entry's weight exceeds shard capacity.
     */
    bool put(K key, V value, std::optional<DurationType> ttl = std::nullopt) {
        const std::size_t new_weight = weight_estimator_(key, value);

        std::lock_guard<std::mutex> lock(mutex_);
        if (!capacity_.can_fit(new_weight)) {
            return false;
        }

        if (auto* existing = store_.find(key); existing != nullptr) {
            capacity_.on_remove(existing->weight);
            policy_.on_erase(key);
            store_.erase(key);
        }

        while (capacity_.needs_eviction(new_weight)) {
            auto victim = policy_.evict_candidate();
            if (!victim.has_value()) {
                return false;
            }
            if (auto* victim_entry = store_.find(*victim); victim_entry != nullptr) {
                capacity_.on_remove(victim_entry->weight);
            }
            policy_.on_erase(*victim);
            store_.erase(*victim);
            stats_.record_eviction();
        }

        const auto expires_at = TTLPolicy<Clock>::compute_expiry(ttl, default_ttl_);
        policy_.on_insert(key);
        store_.upsert(
            std::move(key),
            CacheEntry<V, TimePointType>{
                .value = std::move(value),
                .expires_at = expires_at,
                .weight = new_weight,
            });
        capacity_.on_add(new_weight);
        return true;
    }

    /**
     * @brief Remove a key from the shard if present.
     */
    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto* entry = store_.find(key);
        if (entry == nullptr) {
            return false;
        }
        capacity_.on_remove(entry->weight);
        policy_.on_erase(key);
        store_.erase(key);
        return true;
    }

    /**
     * @brief Check whether a non-expired entry exists for key (does not promote in policy).
     */
    [[nodiscard]] bool contains(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto* entry = store_.find(key);
        if (entry == nullptr) {
            return false;
        }
        if (TTLPolicy<Clock>::is_expired(entry->expires_at)) {
            capacity_.on_remove(entry->weight);
            policy_.on_erase(key);
            store_.erase(key);
            stats_.record_expiration();
            return false;
        }
        return true;
    }

    /**
     * @brief Purge all currently expired entries in this shard.
     * @return Number of expired entries removed.
     */
    std::size_t purge_expired() {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<K> expired_keys;
        store_.for_each_expired(Clock::now(), [&expired_keys](const K& k) {
            expired_keys.push_back(k);
        });

        for (const auto& k : expired_keys) {
            if (auto* entry = store_.find(k); entry != nullptr) {
                capacity_.on_remove(entry->weight);
            }
            policy_.on_erase(k);
            store_.erase(k);
            stats_.record_expiration();
        }
        return expired_keys.size();
    }

    [[nodiscard]] std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return store_.size();
    }

    [[nodiscard]] std::size_t usage() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return capacity_.usage();
    }

    [[nodiscard]] std::size_t capacity() const noexcept {
        return capacity_.limit();
    }

    void clear() {
        std::lock_guard<std::mutex> lock(mutex_);
        store_.clear();
        policy_.clear();
        capacity_.clear();
    }

    [[nodiscard]] CacheStatsSnapshot stats() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return stats_.snapshot(store_.size());
    }

    void reset_stats() noexcept {
        stats_.reset();
    }

private:
    mutable std::mutex mutex_;
    KeyValueStore<K, V, TimePointType> store_;
    Policy policy_;
    CapacityManager capacity_;
    CacheStats stats_;
    std::optional<DurationType> default_ttl_;
    [[no_unique_address]] WeightEst weight_estimator_{};
};

}  // namespace cacheforge
