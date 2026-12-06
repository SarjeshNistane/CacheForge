#pragma once

#include "cacheforge/capacity/capacity_manager.hpp"
#include "cacheforge/concurrency/cache_shard.hpp"
#include "cacheforge/concurrency/sharded_cache.hpp"
#include "cacheforge/concepts.hpp"
#include "cacheforge/policy/lfu_policy.hpp"
#include "cacheforge/policy/lru_policy.hpp"
#include "cacheforge/stats/cache_stats.hpp"
#include "cacheforge/storage/kv_store.hpp"
#include "cacheforge/ttl/reaper_thread.hpp"
#include "cacheforge/ttl/ttl_policy.hpp"
#include "cacheforge/types.hpp"

#include <chrono>

namespace cacheforge {

/// Primary CacheForge facade parameterized by key, value, eviction policy, weight estimator, and clock.
template <
    HashableKey K,
    MovableValue V,
    EvictionPolicy<K> Policy = LRUPolicy<K>,
    WeightEstimator<K, V> WeightEst = EntryCountEstimator,
    ClockLike Clock = std::chrono::steady_clock>
using Cache = ShardedCache<K, V, Policy, WeightEst, Clock>;

/// Convenience alias for an LRU-evicting thread-safe cache.
template <
    HashableKey K,
    MovableValue V,
    WeightEstimator<K, V> WeightEst = EntryCountEstimator,
    ClockLike Clock = std::chrono::steady_clock>
using LRUCache = ShardedCache<K, V, LRUPolicy<K>, WeightEst, Clock>;

/// Convenience alias for an LFU-evicting thread-safe cache.
template <
    HashableKey K,
    MovableValue V,
    WeightEstimator<K, V> WeightEst = EntryCountEstimator,
    ClockLike Clock = std::chrono::steady_clock>
using LFUCache = ShardedCache<K, V, LFUPolicy<K>, WeightEst, Clock>;

}  // namespace cacheforge
