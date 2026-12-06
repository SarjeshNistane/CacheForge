# CacheForge

## What This Is

CacheForge is a high-performance, thread-safe, in-memory caching engine built from scratch in **C++20**. It is designed both as a serious systems-engineering portfolio project and as a structured learning vehicle for modern C++20 idioms, core Data Structures & Algorithms (DSA), concurrent programming, and empirical performance benchmarking.

## Core Value

Deliver predictable **O(1)** cache operations (`get`, `put`, `erase`) under concurrent multi-threaded workloads with pluggable eviction policies (**LRU** and **LFU**), hybrid **TTL** expiration, and reproducible benchmarks—without sacrificing code clarity or type safety.

## Objectives

1. **Advanced C++20 Programming:** Concepts, templates, RAII, move semantics, `std::optional`, `std::chrono::steady_clock`, `std::shared_mutex`, `std::jthread` + `std::stop_token`, `std::string_view` / heterogeneous lookup.
2. **Strong DSA Foundations:** Hash map + doubly linked list for O(1) LRU; frequency-bucketed doubly linked lists (O(1) LFU); optional min-heap / timing structure for TTL reaper; power-of-two sharding.
3. **Eviction Policies:** Both **LRU** (Least Recently Used) and **LFU** (Least Frequently Used, with O(1) tie-breaking by recency).
4. **TTL Expiration:** Hybrid model—lazy expiration on access plus an optional background `std::jthread` reaper.
5. **Concurrency:** Sharded/striped locking (`N` independent shards, each guarded by `std::shared_mutex` or `std::mutex` depending on policy mutation semantics).
6. **Empirical Benchmarking:** Google Benchmark suite measuring single-thread latency, multi-thread throughput scaling across shard counts, and hit-rate / eviction overhead.
7. **Portfolio Quality:** Clean CMake project layout, comprehensive GoogleTest unit + concurrency tests, CI-ready build, and educational documentation.

## Scope

### In Scope (v1 / MVP + Core)
- Generic template API `Cache<Key, Value, Policy>` constrained with C++20 `concepts` (hashable, equality-comparable, movable/copyable).
- **LRU** eviction policy in O(1) time.
- **LFU** eviction policy in O(1) time (frequency buckets + doubly linked lists).
- **TTL** support per-entry (optional default TTL + per-`put` TTL override) using `std::chrono::steady_clock`.
- Hybrid expiration: lazy check on `get`/`contains` + optional background `std::jthread` reaper with `std::stop_token`.
- Thread-safe **Sharded Cache** wrapper distributing keys across `N` shards to reduce lock contention.
- Cache statistics/telemetry (hits, misses, evictions, expirations, current size).
- Small interactive CLI demo showcasing LRU/LFU/TTL behavior.
- GoogleTest unit & multi-threaded stress tests + Google Benchmark performance suite.

### Out of Scope (v1)
- Network protocol / TCP server (e.g., Redis RESP).
- Disk persistence / Write-Ahead Logging (WAL) / snapshots.
- Distributed clustering / replication.
- Lock-free / hazard-pointer memory reclamation (kept out of v1 to keep concurrency sound and educational).

## Key Architectural Decisions

| Decision | Choice | Rationale |
|---|---|---|
| **Form Factor** | C++20 library + CLI demo + benchmark suite | Cleanest for portfolio, unit testing, and microbenchmarking without network I/O noise. |
| **API & Types** | Generic `Cache<K, V>` with C++20 `concepts` | Demonstrates modern C++20 type constraints, move semantics, and zero-overhead abstractions. |
| **Concurrency** | Sharded/striped locking (`N` shards, `std::shared_mutex` / per-shard lock) | Scales across CPU cores by reducing contention by ~`N`x while remaining maintainable and deadlock-free. |
| **TTL Expiration** | Hybrid: lazy on access + optional `std::jthread` reaper | Preserves O(1) fast path on reads/writes while bounding memory growth from unaccessed expired keys; showcases `std::jthread` + `std::stop_token`. |
| **Build & Test** | CMake + GoogleTest + Google Benchmark (`FetchContent`) | Industry-standard C++ ecosystem; reproducible builds and rigorous microbenchmarks. |

## Environment Notes

- **OS:** Windows
- **Detected Toolchain:** `git` 2.56.0, MSYS2 `g++` 16.2.0. (`cmake` was not on default `PATH` during initialization—verify/install CMake in Phase 1).
