#pragma once

#include "cacheforge/types.hpp"

#include <atomic>
#include <cstddef>
#include <cstdint>

namespace cacheforge {

/**
 * @brief Lock-free cache telemetry counters using relaxed atomic operations.
 */
struct CacheStats {
    std::atomic<std::uint64_t> hits{0};
    std::atomic<std::uint64_t> misses{0};
    std::atomic<std::uint64_t> evictions{0};
    std::atomic<std::uint64_t> expirations{0};

    void record_hit() noexcept {
        hits.fetch_add(1, std::memory_order_relaxed);
    }

    void record_miss() noexcept {
        misses.fetch_add(1, std::memory_order_relaxed);
    }

    void record_eviction() noexcept {
        evictions.fetch_add(1, std::memory_order_relaxed);
    }

    void record_expiration() noexcept {
        expirations.fetch_add(1, std::memory_order_relaxed);
    }

    [[nodiscard]] CacheStatsSnapshot snapshot(std::size_t current_size = 0) const noexcept {
        return CacheStatsSnapshot{
            .hits = hits.load(std::memory_order_relaxed),
            .misses = misses.load(std::memory_order_relaxed),
            .evictions = evictions.load(std::memory_order_relaxed),
            .expirations = expirations.load(std::memory_order_relaxed),
            .current_size = current_size,
        };
    }

    void reset() noexcept {
        hits.store(0, std::memory_order_relaxed);
        misses.store(0, std::memory_order_relaxed);
        evictions.store(0, std::memory_order_relaxed);
        expirations.store(0, std::memory_order_relaxed);
    }
};

}  // namespace cacheforge
