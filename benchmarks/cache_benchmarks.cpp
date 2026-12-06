#include "cacheforge/cache.hpp"

#include <benchmark/benchmark.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <random>
#include <vector>

namespace {

std::vector<int> make_uniform_keys(std::size_t count, int max_key, std::uint64_t seed) {
    std::mt19937_64 rng(seed);
    std::uniform_int_distribution<int> dist(0, max_key - 1);
    std::vector<int> keys;
    keys.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        keys.push_back(dist(rng));
    }
    return keys;
}

std::vector<int> make_skewed_keys(std::size_t count, int hot_keys, int total_keys, std::uint64_t seed) {
    std::mt19937_64 rng(seed);
    std::bernoulli_distribution is_hot(0.80);
    std::uniform_int_distribution<int> hot_dist(0, hot_keys - 1);
    std::uniform_int_distribution<int> cold_dist(hot_keys, total_keys - 1);

    std::vector<int> keys;
    keys.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        keys.push_back(is_hot(rng) ? hot_dist(rng) : cold_dist(rng));
    }
    return keys;
}

void BM_LRU_SingleThread_PutGet(benchmark::State& state) {
    constexpr std::size_t kCapacity = 4096;
    constexpr int kKeySpace = 8192;
    const auto keys = make_uniform_keys(65536, kKeySpace, 42);

    cacheforge::LRUCache<int, int> cache(cacheforge::CacheConfig{
        .capacity = kCapacity,
        .num_shards = 1,
    });
    for (int i = 0; i < static_cast<int>(kCapacity); ++i) {
        cache.put(i, i);
    }

    std::size_t idx = 0;
    for (auto _ : state) {
        const int k = keys[idx++ & 65535];
        if ((idx & 3U) == 0U) {
            cache.put(k, k);
        } else {
            auto v = cache.get(k);
            benchmark::DoNotOptimize(v);
        }
    }
    state.SetItemsProcessed(state.iterations());
}
BENCHMARK(BM_LRU_SingleThread_PutGet);

void BM_LFU_SingleThread_PutGet(benchmark::State& state) {
    constexpr std::size_t kCapacity = 4096;
    constexpr int kKeySpace = 8192;
    const auto keys = make_uniform_keys(65536, kKeySpace, 42);

    cacheforge::LFUCache<int, int> cache(cacheforge::CacheConfig{
        .capacity = kCapacity,
        .num_shards = 1,
    });
    for (int i = 0; i < static_cast<int>(kCapacity); ++i) {
        cache.put(i, i);
    }

    std::size_t idx = 0;
    for (auto _ : state) {
        const int k = keys[idx++ & 65535];
        if ((idx & 3U) == 0U) {
            cache.put(k, k);
        } else {
            auto v = cache.get(k);
            benchmark::DoNotOptimize(v);
        }
    }
    state.SetItemsProcessed(state.iterations());
}
BENCHMARK(BM_LFU_SingleThread_PutGet);

void BM_LRU_TTL_Overhead(benchmark::State& state) {
    constexpr std::size_t kCapacity = 4096;
    constexpr int kKeySpace = 8192;
    const auto keys = make_uniform_keys(65536, kKeySpace, 99);

    cacheforge::LRUCache<int, int> cache(cacheforge::CacheConfig{
        .capacity = kCapacity,
        .num_shards = 1,
        .default_ttl = std::chrono::seconds(60),
    });
    for (int i = 0; i < static_cast<int>(kCapacity); ++i) {
        cache.put(i, i);
    }

    std::size_t idx = 0;
    for (auto _ : state) {
        const int k = keys[idx++ & 65535];
        if ((idx & 3U) == 0U) {
            cache.put(k, k);
        } else {
            auto v = cache.get(k);
            benchmark::DoNotOptimize(v);
        }
    }
    state.SetItemsProcessed(state.iterations());
}
BENCHMARK(BM_LRU_TTL_Overhead);

class ShardedCacheFixture : public benchmark::Fixture {
public:
    void SetUp(const benchmark::State& state) override {
        if (state.thread_index() == 0) {
            const auto num_shards = static_cast<std::size_t>(state.range(0));
            cache_ = std::make_unique<cacheforge::LRUCache<int, int>>(cacheforge::CacheConfig{
                .capacity = 16384,
                .num_shards = num_shards,
            });
            for (int i = 0; i < 16384; ++i) {
                cache_->put(i, i);
            }
            keys_ = make_uniform_keys(65536, 32768, 123);
        }
    }

    void TearDown(const benchmark::State& state) override {
        if (state.thread_index() == 0) {
            cache_.reset();
            keys_.clear();
        }
    }

    std::unique_ptr<cacheforge::LRUCache<int, int>> cache_;
    std::vector<int> keys_;
};

BENCHMARK_DEFINE_F(ShardedCacheFixture, BM_ShardedCache_MultiThread)(benchmark::State& state) {
    std::size_t idx = static_cast<std::size_t>(state.thread_index()) * 131U;
    for (auto _ : state) {
        const int k = keys_[idx++ & 65535];
        if ((idx & 7U) == 0U) {
            cache_->put(k, k);
        } else {
            auto v = cache_->get(k);
            benchmark::DoNotOptimize(v);
        }
    }
    state.SetItemsProcessed(state.iterations());
}

BENCHMARK_REGISTER_F(ShardedCacheFixture, BM_ShardedCache_MultiThread)
    ->Arg(1)
    ->Arg(4)
    ->Arg(16)
    ->Arg(64)
    ->Threads(1)
    ->Threads(2)
    ->Threads(4)
    ->Threads(8)
    ->UseRealTime();

template <typename Policy>
void BM_SkewedWorkload_HitRate(benchmark::State& state) {
    constexpr std::size_t kCapacity = 512;
    constexpr int kHotKeys = 256;
    constexpr int kTotalKeys = 4096;
    const auto keys = make_skewed_keys(65536, kHotKeys, kTotalKeys, 777);

    cacheforge::Cache<int, int, Policy> cache(cacheforge::CacheConfig{
        .capacity = kCapacity,
        .num_shards = 1,
    });

    std::size_t idx = 0;
    for (auto _ : state) {
        const int k = keys[idx++ & 65535];
        auto v = cache.get(k);
        if (!v.has_value()) {
            cache.put(k, k);
        }
        benchmark::DoNotOptimize(v);
    }

    const auto snap = cache.stats();
    state.counters["hit_rate"] = snap.hit_rate();
    state.SetItemsProcessed(state.iterations());
}
BENCHMARK_TEMPLATE(BM_SkewedWorkload_HitRate, cacheforge::LRUPolicy<int>);
BENCHMARK_TEMPLATE(BM_SkewedWorkload_HitRate, cacheforge::LFUPolicy<int>);

}  // namespace

BENCHMARK_MAIN();
