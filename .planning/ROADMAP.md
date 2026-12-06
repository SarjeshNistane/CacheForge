# Roadmap: CacheForge

## Milestones

- **M1: Core Single-Threaded Engine (Phases 1–3)** — CMake + C++20 foundation, O(1) LRU, O(1) LFU, full unit tests.
- **M2: Production Features (Phases 4–5)** — Hybrid TTL expiration (`std::jthread` reaper) + Sharded thread-safe concurrency + telemetry.
- **M3: Benchmarking & Portfolio Release (Phase 6)** — Google Benchmark suite, CLI demo, documentation, and GitHub-ready polish.

## Phases

### Phase 1: Project Foundation & Core Concepts
**Goal:** Establish a clean, warning-free C++20 CMake build with GoogleTest and Google Benchmark, core C++20 concepts, and repository layout.
**Requirements:** `API-01`, `NFR-01`
**Acceptance Criteria:**
1. CMake configures and builds cleanly with C++20 and strict compiler warnings (`-Wall -Wextra -Wpedantic`).
2. GoogleTest and Google Benchmark are integrated and a smoke test passes via `ctest`.
3. Core C++20 concepts (`HashableKey`, `CachePolicy`, etc.) and common types (`CacheStats`, `CacheConfig`) are defined and documented.

### Phase 2: O(1) LRU Cache Engine
**Goal:** Implement the single-threaded generic `LRUCache<K, V>` using a hash map and intrusive/node-based doubly linked list with O(1) operations.
**Requirements:** `API-02..06`, `EVICT-01`, `NFR-02`, `NFR-03`
**Acceptance Criteria:**
1. `get`, `put`, `erase`, `contains`, `size`, `capacity`, and `clear` operate in O(1) average time.
2. Capacity eviction always removes the least recently used entry; `get` and `put` (update) refresh recency.
3. Edge cases (capacity = 0 or 1, updating existing keys, move-only values, missing keys) pass comprehensive GoogleTest suites.

### Phase 3: O(1) LFU Cache Engine
**Goal:** Implement the single-threaded generic `LFUCache<K, V>` using frequency-bucketed doubly linked lists with O(1) eviction and LRU tie-breaking.
**Requirements:** `EVICT-02`, `EVICT-03`
**Acceptance Criteria:**
1. `get`, `put`, and `erase` operate in O(1) average time.
2. Eviction removes the entry with the lowest access frequency; ties are broken by least recently used within that frequency bucket.
3. Updating an existing key increments its frequency and updates its value without leaking empty frequency buckets.
4. Both `LRUCache` and `LFUCache` satisfy a unified `CacheEngine` C++20 concept.

### Phase 4: Hybrid TTL Expiration & `std::jthread` Reaper
**Goal:** Add `std::chrono::steady_clock`-based TTL support with lazy expiration on access and an optional background `std::jthread` reaper.
**Requirements:** `TTL-01`, `TTL-02`, `TTL-03`
**Acceptance Criteria:**
1. Entries can be inserted with a default TTL or per-`put` TTL (or no expiration).
2. Expired entries are never returned by `get` or `contains`, and are evicted/cleaned lazily.
3. Enabling the background reaper spawns a `std::jthread` that periodically purges expired entries and stops cleanly on destruction via `std::stop_token` (RAII, zero dangling threads).
4. Deterministic/controllable clock or fast-duration tests verify expiration reliably without flaky sleeps.

### Phase 5: Sharded Concurrency & Telemetry
**Goal:** Build the thread-safe `ShardedCache<K, V, Engine>` wrapper using `N` independent shards, per-shard locking, and atomic telemetry counters.
**Requirements:** `CONC-01`, `CONC-02`, `CONC-03`, `OBS-01`, `NFR-04`
**Acceptance Criteria:**
1. Keys are deterministically routed to `N` independent shards via hash mixing.
2. Concurrent `get`, `put`, `erase`, `stats`, and background reaper operations execute safely without data races or deadlocks under multi-threaded stress tests (e.g., 8–16 threads).
3. `CacheStats` accurately tracks hits, misses, evictions, and expirations using lock-free `std::atomic` counters.

### Phase 6: Benchmarks, CLI Demo & Portfolio Polish
**Goal:** Measure and document CacheForge's performance with Google Benchmark, build a small interactive CLI demo, and finalize GitHub portfolio documentation.
**Requirements:** `BENCH-01`, `CLI-01`, `DOC-01`
**Acceptance Criteria:**
1. Google Benchmark suite runs and reports single-threaded LRU vs. LFU latency and multi-threaded throughput scaling across 1, 2, 4, 8+ threads and shard counts.
2. CLI demo executable allows interactive `put`/`get`/`erase`/`stats` testing with LRU, LFU, and TTL.
3. `README.md` includes project overview, architecture diagram, build/test/benchmark instructions, and sample benchmark results.
