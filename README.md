# CacheForge

[![CI & GitHub Pages](https://github.com/SarjeshNistane/CacheForge/actions/workflows/ci-pages.yml/badge.svg)](https://github.com/SarjeshNistane/CacheForge/actions/workflows/ci-pages.yml)
[![Live Browser Demo](https://img.shields.io/badge/Live%20Demo-WebAssembly-blue?logo=webassembly)](https://sarjeshnistane.github.io/CacheForge/)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C?logo=cplusplus)](https://en.cppreference.com/w/cpp/20)
[![License: MIT](https://img.shields.io/badge/License-MIT-green.svg)](LICENSE)

**CacheForge** is a modular, thread-safe, in-memory caching engine built from scratch in **C++20**. Designed as a systems-programming and data-structures showcase, it delivers predictable **$O(1)$** cache operations with compile-time policy composition, hybrid TTL expiration, sharded multi-core concurrency, GoogleTest/Google Benchmark suites, and a live **WebAssembly** playground.

**[Try the Live Browser Demo](https://sarjeshnistane.github.io/CacheForge/)**

---

## Key Highlights

- **C++20 Concepts & Zero-Overhead Policies:** `HashableKey`, `MovableValue`, `EvictionPolicy`, `WeightEstimator`, and `ClockLike` enforce type safety at compile time without virtual dispatch on the hot path.
- **$O(1)$ Eviction Policies:**
  - **LRU (`LRUCache`):** Hash map + `std::list` using `std::list::splice` for $O(1)$ pointer relinking without heap allocations on access.
  - **LFU (`LFUCache`):** Frequency-bucketed doubly linked lists with `min_freq_` tracking for $O(1)$ insertion, access, and LRU tie-broken eviction.
- **Hybrid TTL Expiration:** `std::chrono::steady_clock`-based lazy expiration on access combined with an optional RAII background `std::jthread` + `std::stop_token` reaper.
- **Sharded Concurrency & Telemetry:** Power-of-two `alignas(64)` shards with SplitMix64 hash mixing to prevent false sharing and reduce lock contention, paired with lock-free `std::atomic` hit/miss/eviction/expiration counters.
- **Move-Only Value Support:** Retrieve and transfer ownership of non-copyable types (e.g., `std::unique_ptr<T>`) via `take()`.
- **Flexible Capacity Management:** Enforce limits by entry count (`EntryCountEstimator`) or custom byte weight (`ByteSizeEstimator`).

---

## Architecture

```mermaid
flowchart TB
    Client["Client / CLI Demo / Benchmarks / WASM Bridge"]
    Sharded["ShardedCache&lt;K, V, Policy, WeightEst, Clock&gt;\n(Power-of-2 shards, SplitMix64 routing, std::jthread reaper)"]
    Shard["CacheShard (alignas(64), std::mutex)"]
    KV["KeyValueStore\n(std::unordered_map)"]
    Policy["EvictionPolicy\n(LRUPolicy / LFUPolicy)"]
    TTL["TTLPolicy\n(steady_clock)"]
    Cap["CapacityManager\n(Count / Byte Weight)"]
    Stats["CacheStats\n(std::atomic counters)"]

    Client --> Sharded
    Sharded --> Shard
    Shard --> KV
    Shard --> Policy
    Shard --> TTL
    Shard --> Cap
    Shard --> Stats
```

### Time & Space Complexity

| Operation | `LRUCache` | `LFUCache` | Notes |
|---|---|---|---|
| `put(k, v, ttl)` | $O(1)$ avg | $O(1)$ avg | Hash lookup + list `splice` / bucket move |
| `get(k)` / `take(k)` | $O(1)$ avg | $O(1)$ avg | Includes $O(1)$ lazy TTL check |
| `erase(k)` | $O(1)$ avg | $O(1)$ avg | Removes from store, policy, and capacity |
| `stats()` | $O(S)$ | $O(S)$ | Aggregates atomic counters across $S$ shards |
| Space | $O(N)$ | $O(N)$ | $N$ stored entries + per-shard fixed overhead |

### Engineering Trade-Offs

- **Per-shard `std::mutex` over `std::shared_mutex`:** Both LRU and LFU mutate recency/frequency metadata on every `get()`, so reads are not read-only. An exclusive per-shard `std::mutex` with `alignas(64)` cache-line padding avoids lock-upgrade races and false sharing.
- **Deterministic TTL Testing:** `ClockLike` lets unit tests inject a `FakeClock`, verifying TTL expiration and `purge_expired()` in `0 ms` with zero flaky sleeps.
- **Single-Threaded WASM Mode:** Because GitHub Pages does not send COOP/COEP headers for `SharedArrayBuffer` pthreads, the [WASM bridge](wasm/wasm_bridge.cpp) runs `ShardedCache` with `reap_interval = std::nullopt` and triggers `purgeExpired()` from a JS timer, keeping 100% of the C++20 core identical.

---

## Quick Start (C++20 Library)

```cpp
#include <chrono>
#include <memory>
#include <string>

#include "cacheforge/cache.hpp"

int main() {
    cacheforge::LRUCache<std::string, std::unique_ptr<int>> cache(
        cacheforge::CacheConfig{
            .capacity = 1024,
            .num_shards = 16,
            .default_ttl = std::chrono::seconds(30),
        });

    cache.put("answer", std::make_unique<int>(42));
    if (auto answer = cache.take("answer")) {
        // Ownership of unique_ptr transferred out of the cache
    }
}
```

---

## Build, Test & Benchmarks

Requires a **C++20** compiler and **CMake 3.20+**. GoogleTest (`v1.15.2`) and Google Benchmark (`v1.9.1`) are fetched automatically by CMake.

### Linux / macOS
```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

### Windows (MinGW)
```powershell
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

### Run CLI Demo & Benchmarks
```bash
# Interactive CLI (put, get, erase, stats, mode lru|lfu)
./build/cli_demo

# Google Benchmark suite
./build/cache_benchmarks --benchmark_min_time=0.1s
```

---

## Benchmark Results

Measured with `.\build\cache_benchmarks.exe --benchmark_min_time=0.05s` on a 12-core x86_64 CPU (2688 MHz, MinGW GCC 16.2.0, `-O3`, Release build):

| Benchmark | Latency / Op | Throughput / Metric |
|---|---|---|
| `BM_LRU_SingleThread_PutGet` | `86.1 ns` | `10.70M items/s` |
| `BM_LFU_SingleThread_PutGet` | `101 ns` | `10.70M items/s` |
| `BM_LRU_TTL_Overhead` | `97.5 ns` | `9.18M items/s` |
| `ShardedCache` (8 threads, **1 shard**) | `1293 ns` | `773.2k items/s` |
| `ShardedCache` (8 threads, **64 shards**) | `454 ns` | `2.20M items/s` (**2.85×** scaling) |
| `BM_SkewedWorkload_HitRate<LRUPolicy>` | `94.5 ns` | `79.84%` hit rate |
| `BM_SkewedWorkload_HitRate<LFUPolicy>` | `129 ns` | `81.62%` hit rate |

---

## Project Layout

```text
CacheForge/
├── include/cacheforge/          # Header-only C++20 library
│   ├── cache.hpp                # Public Cache, LRUCache, LFUCache aliases
│   ├── concepts.hpp             # C++20 concepts (HashableKey, EvictionPolicy, ClockLike, ...)
│   ├── types.hpp                # CacheConfig, CacheStatsSnapshot
│   ├── policy/                  # O(1) LRUPolicy & LFUPolicy
│   ├── storage/                 # Generic KeyValueStore
│   ├── ttl/                     # TTLPolicy & std::jthread ReaperThread
│   ├── capacity/                # EntryCount & ByteSize capacity management
│   ├── stats/                   # Lock-free atomic CacheStats
│   └── concurrency/             # CacheShard & ShardedCache
├── tests/                       # 34 GoogleTest unit & multi-threaded stress tests
├── benchmarks/                  # Google Benchmark latency, scaling & hit-rate suite
├── examples/                    # Interactive CLI demo
├── wasm/ & web/                 # Emscripten WASM bridge & GitHub Pages UI
└── .github/workflows/           # CI (CMake + CTest) & GitHub Pages WASM deployment
```

## License

MIT — see [LICENSE](LICENSE).
