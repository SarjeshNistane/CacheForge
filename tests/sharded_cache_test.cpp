#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <cstddef>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "cacheforge/cache.hpp"

namespace cacheforge::testing {
namespace {

struct FakeClock {
    using duration = std::chrono::steady_clock::duration;
    using rep = duration::rep;
    using period = duration::period;
    using time_point = std::chrono::time_point<FakeClock, duration>;
    static constexpr bool is_steady = true;

    static inline std::atomic<rep> ticks{0};

    static time_point now() noexcept {
        return time_point(duration(ticks.load(std::memory_order_relaxed)));
    }

    static void advance(duration d) noexcept {
        ticks.fetch_add(d.count(), std::memory_order_relaxed);
    }

    static void reset() noexcept {
        ticks.store(1'000'000, std::memory_order_relaxed);
    }
};

static_assert(ClockLike<FakeClock>);

TEST(ShardedCacheTest, SingleShardLRUEvictionAndStats) {
    LRUCache<int, std::string> cache(CacheConfig{
        .capacity = 2,
        .num_shards = 1,
    });

    EXPECT_EQ(cache.shard_count(), 1u);
    EXPECT_EQ(cache.capacity(), 2u);

    EXPECT_TRUE(cache.put(1, "one"));
    EXPECT_TRUE(cache.put(2, "two"));
    EXPECT_EQ(cache.get(1), "one");  // Promotes 1 to MRU; 2 is LRU.

    EXPECT_TRUE(cache.put(3, "three"));  // Evicts 2.
    EXPECT_EQ(cache.get(2), std::nullopt);
    EXPECT_EQ(cache.get(1), "one");
    EXPECT_EQ(cache.get(3), "three");

    const auto s = cache.stats();
    EXPECT_EQ(s.hits, 3u);
    EXPECT_EQ(s.misses, 1u);
    EXPECT_EQ(s.evictions, 1u);
    EXPECT_EQ(s.current_size, 2u);
}

TEST(ShardedCacheTest, SingleShardLFUEviction) {
    LFUCache<int, int> cache(CacheConfig{
        .capacity = 2,
        .num_shards = 1,
    });

    EXPECT_TRUE(cache.put(1, 10));
    EXPECT_TRUE(cache.put(2, 20));
    EXPECT_EQ(cache.get(1), 10);
    EXPECT_EQ(cache.get(1), 10);  // key 1 has freq 3; key 2 has freq 1.

    EXPECT_TRUE(cache.put(3, 30));  // Evicts 2.
    EXPECT_EQ(cache.get(2), std::nullopt);
    EXPECT_EQ(cache.get(1), 10);
    EXPECT_EQ(cache.get(3), 30);
}

TEST(ShardedCacheTest, OverwriteUpdatesValueAndWeight) {
    LRUCache<int, std::string> cache(CacheConfig{
        .capacity = 2,
        .num_shards = 1,
    });

    EXPECT_TRUE(cache.put(1, "v1"));
    EXPECT_TRUE(cache.put(1, "v2"));
    EXPECT_EQ(cache.size(), 1u);
    EXPECT_EQ(cache.get(1), "v2");

    EXPECT_TRUE(cache.erase(1));
    EXPECT_FALSE(cache.erase(1));
    EXPECT_EQ(cache.size(), 0u);
}

TEST(ShardedCacheTest, SupportsMoveOnlyValuesWithTake) {
    LRUCache<std::string, std::unique_ptr<int>> cache(CacheConfig{
        .capacity = 2,
        .num_shards = 2,
    });

    EXPECT_TRUE(cache.put("answer", std::make_unique<int>(42)));
    auto value = cache.take("answer");

    ASSERT_TRUE(value.has_value());
    ASSERT_NE(value->get(), nullptr);
    EXPECT_EQ(**value, 42);
    EXPECT_EQ(cache.take("answer"), std::nullopt);
    EXPECT_EQ(cache.size(), 0u);
}

TEST(ShardedCacheTest, ByteWeightCapacityEvictsMultipleAndRejectsOversized) {
    struct StringLenEstimator {
        std::size_t operator()(const std::string&, const std::string& val) const noexcept {
            return val.size();
        }
    };

    LRUCache<std::string, std::string, StringLenEstimator> cache(CacheConfig{
        .capacity = 10,
        .num_shards = 1,
    });

    EXPECT_TRUE(cache.put("a", "1234"));  // weight 4
    EXPECT_TRUE(cache.put("b", "5678"));  // weight 4 (total 8)
    EXPECT_EQ(cache.usage(), 8u);

    // Inserting weight 7 requires evicting both "a" and "b" (4 + 7 = 11 > 10).
    EXPECT_TRUE(cache.put("c", "abcdefg"));
    EXPECT_EQ(cache.usage(), 7u);
    EXPECT_EQ(cache.size(), 1u);
    EXPECT_FALSE(cache.contains("a"));
    EXPECT_FALSE(cache.contains("b"));
    EXPECT_TRUE(cache.contains("c"));

    // Item exceeding total capacity (11 > 10) is rejected without disturbing existing entries.
    EXPECT_FALSE(cache.put("huge", "12345678901"));
    EXPECT_TRUE(cache.contains("c"));
}

TEST(ShardedCacheTest, DeterministicFakeClockTTLAndPurge) {
    FakeClock::reset();

    LRUCache<int, std::string, EntryCountEstimator, FakeClock> cache(CacheConfig{
        .capacity = 16,
        .num_shards = 4,
        .default_ttl = std::chrono::milliseconds(100),
    });

    EXPECT_TRUE(cache.put(1, "default_ttl"));
    EXPECT_TRUE(cache.put(2, "short_ttl", std::chrono::milliseconds(30)));
    EXPECT_TRUE(cache.put(3, "long_ttl", std::chrono::milliseconds(500)));

    FakeClock::advance(std::chrono::milliseconds(40));
    // Key 2 is lazily expired on get().
    EXPECT_EQ(cache.get(2), std::nullopt);
    EXPECT_EQ(cache.get(1), "default_ttl");
    EXPECT_EQ(cache.get(3), "long_ttl");

    FakeClock::advance(std::chrono::milliseconds(70));
    // Now total elapsed = 110ms: key 1 is expired; key 3 is still alive.
    EXPECT_FALSE(cache.contains(1));
    EXPECT_TRUE(cache.contains(3));

    FakeClock::advance(std::chrono::milliseconds(400));
    // Now key 3 is expired; purge_expired() removes it cleanly.
    EXPECT_EQ(cache.purge_expired(), 1u);
    EXPECT_EQ(cache.size(), 0u);

    const auto s = cache.stats();
    EXPECT_EQ(s.expirations, 3u);
}

TEST(ShardedCacheTest, ShardCountRoundsUpToPowerOfTwoAndClearWorks) {
    LRUCache<int, int> cache(CacheConfig{
        .capacity = 100,
        .num_shards = 5,
    });

    EXPECT_EQ(cache.shard_count(), 8u);

    for (int i = 0; i < 40; ++i) {
        EXPECT_TRUE(cache.put(i, i * 10));
    }
    EXPECT_EQ(cache.size(), 40u);

    cache.clear();
    EXPECT_EQ(cache.size(), 0u);
    EXPECT_EQ(cache.usage(), 0u);
}

TEST(ShardedCacheTest, MultiThreadedStressWithActiveReaperThread) {
    constexpr std::size_t kCapacity = 256;
    constexpr int kNumThreads = 12;
    constexpr int kOpsPerThread = 1000;

    LRUCache<int, int> cache(CacheConfig{
        .capacity = kCapacity,
        .num_shards = 8,
        .default_ttl = std::chrono::milliseconds(20),
        .reap_interval = std::chrono::milliseconds(5),
    });

    std::vector<std::jthread> workers;
    workers.reserve(kNumThreads);

    for (int t = 0; t < kNumThreads; ++t) {
        workers.emplace_back([&cache, t]() {
            for (int i = 0; i < kOpsPerThread; ++i) {
                const int key = (t * 37 + i) % 512;
                switch (i % 4) {
                    case 0:
                        cache.put(key, i);
                        break;
                    case 1:
                        (void)cache.get(key);
                        break;
                    case 2:
                        (void)cache.contains(key);
                        break;
                    case 3:
                        if (i % 8 == 3) {
                            (void)cache.erase(key);
                        } else {
                            (void)cache.stats();
                        }
                        break;
                }
            }
        });
    }

    workers.clear();  // Joins all std::jthreads.

    EXPECT_LE(cache.size(), kCapacity);
    const auto s = cache.stats();
    EXPECT_GT(s.hits + s.misses, 0u);
}

}  // namespace
}  // namespace cacheforge::testing
