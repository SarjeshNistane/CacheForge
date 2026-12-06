#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace cacheforge {

using Duration = std::chrono::steady_clock::duration;
using TimePoint = std::chrono::steady_clock::time_point;

/// Configuration options for Cache / ShardedCache.
struct CacheConfig {
    std::size_t capacity{1024};
    std::size_t num_shards{16};
    std::optional<Duration> default_ttl{std::nullopt};
    std::optional<Duration> reap_interval{std::nullopt};
};

/// Immutable point-in-time snapshot of cache telemetry.
struct CacheStatsSnapshot {
    std::uint64_t hits{0};
    std::uint64_t misses{0};
    std::uint64_t evictions{0};
    std::uint64_t expirations{0};
    std::size_t current_size{0};

    [[nodiscard]] constexpr double hit_rate() const noexcept {
        const auto total = hits + misses;
        return total == 0 ? 0.0 : static_cast<double>(hits) / static_cast<double>(total);
    }

    constexpr bool operator==(const CacheStatsSnapshot&) const noexcept = default;
};

}  // namespace cacheforge
