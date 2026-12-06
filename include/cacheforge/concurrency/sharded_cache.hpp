#pragma once

#include "cacheforge/capacity/capacity_manager.hpp"
#include "cacheforge/concurrency/cache_shard.hpp"
#include "cacheforge/concepts.hpp"
#include "cacheforge/policy/lru_policy.hpp"
#include "cacheforge/ttl/reaper_thread.hpp"
#include "cacheforge/types.hpp"

#include <algorithm>
#include <bit>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace cacheforge {

/**
 * @brief Thread-safe, N-shard partitioned cache engine.
 *
 * Keys are routed to one of N power-of-two aligned CacheShard instances using a
 * bitmixed hash (`hash & (num_shards - 1)`), reducing lock contention by ~Nx across
 * concurrent threads. Optionally runs an RAII ReaperThread to purge expired entries
 * in the background.
 */
template <
    HashableKey K,
    MovableValue V,
    EvictionPolicy<K> Policy = LRUPolicy<K>,
    WeightEstimator<K, V> WeightEst = EntryCountEstimator,
    ClockLike Clock = std::chrono::steady_clock>
class ShardedCache {
public:
    using ShardType = CacheShard<K, V, Policy, WeightEst, Clock>;
    using DurationType = typename Clock::duration;

    explicit ShardedCache(CacheConfig config = {}, WeightEst estimator = WeightEst{})
        : total_capacity_(config.capacity) {
        const std::size_t shard_count = std::bit_ceil(std::max<std::size_t>(1, config.num_shards));
        shard_mask_ = shard_count - 1;

        std::optional<DurationType> shard_default_ttl;
        if (config.default_ttl.has_value()) {
            shard_default_ttl = std::chrono::duration_cast<DurationType>(*config.default_ttl);
        }

        const std::size_t base_cap = config.capacity / shard_count;
        const std::size_t remainder = config.capacity % shard_count;

        shards_.reserve(shard_count);
        for (std::size_t i = 0; i < shard_count; ++i) {
            const std::size_t shard_cap = base_cap + (i < remainder ? 1 : 0);
            shards_.push_back(std::make_unique<ShardType>(shard_cap, shard_default_ttl, estimator));
        }

        if (config.reap_interval.has_value()) {
            reaper_ = std::make_unique<ReaperThread>(
                *config.reap_interval,
                [this]() { (void)purge_expired(); });
        }
    }

    ShardedCache(const ShardedCache&) = delete;
    ShardedCache& operator=(const ShardedCache&) = delete;
    ShardedCache(ShardedCache&&) = delete;
    ShardedCache& operator=(ShardedCache&&) = delete;

    ~ShardedCache() {
        // Explicitly stop the background reaper before destroying shards_.
        if (reaper_) {
            reaper_->stop();
        }
    }

    [[nodiscard]] std::optional<V> get(const K& key) {
        return shard_for(key).get(key);
    }

    [[nodiscard]] std::optional<V> take(const K& key) {
        return shard_for(key).take(key);
    }

    bool put(K key, V value, std::optional<DurationType> ttl = std::nullopt) {
        auto& shard = shard_for(key);
        return shard.put(std::move(key), std::move(value), ttl);
    }

    bool erase(const K& key) {
        return shard_for(key).erase(key);
    }

    [[nodiscard]] bool contains(const K& key) {
        return shard_for(key).contains(key);
    }

    std::size_t purge_expired() {
        std::size_t total_purged = 0;
        for (const auto& shard : shards_) {
            total_purged += shard->purge_expired();
        }
        return total_purged;
    }

    [[nodiscard]] std::size_t size() const {
        std::size_t total = 0;
        for (const auto& shard : shards_) {
            total += shard->size();
        }
        return total;
    }

    [[nodiscard]] std::size_t usage() const {
        std::size_t total = 0;
        for (const auto& shard : shards_) {
            total += shard->usage();
        }
        return total;
    }

    [[nodiscard]] std::size_t capacity() const noexcept {
        return total_capacity_;
    }

    [[nodiscard]] std::size_t shard_count() const noexcept {
        return shards_.size();
    }

    void clear() {
        for (const auto& shard : shards_) {
            shard->clear();
        }
    }

    [[nodiscard]] CacheStatsSnapshot stats() const {
        CacheStatsSnapshot total;
        for (const auto& shard : shards_) {
            const auto s = shard->stats();
            total.hits += s.hits;
            total.misses += s.misses;
            total.evictions += s.evictions;
            total.expirations += s.expirations;
            total.current_size += s.current_size;
        }
        return total;
    }

    void reset_stats() noexcept {
        for (const auto& shard : shards_) {
            shard->reset_stats();
        }
    }

private:
    [[nodiscard]] std::size_t shard_index(const K& key) const noexcept {
        std::uint64_t h = static_cast<std::uint64_t>(std::hash<K>{}(key));
        // SplitMix64-style finalizer to spread sequential keys evenly across shards.
        h ^= h >> 33;
        h *= 0xff51afd7ed558ccdULL;
        h ^= h >> 33;
        h *= 0xc4ceb9fe1a85ec53ULL;
        h ^= h >> 33;
        return h & shard_mask_;
    }

    [[nodiscard]] ShardType& shard_for(const K& key) const noexcept {
        return *shards_[shard_index(key)];
    }

    std::size_t total_capacity_{0};
    std::size_t shard_mask_{0};
    std::vector<std::unique_ptr<ShardType>> shards_;
    std::unique_ptr<ReaperThread> reaper_;
};

}  // namespace cacheforge
