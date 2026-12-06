# Requirements: CacheForge

**Defined:** 2026-12-06
**Core Value:** O(1) thread-safe in-memory caching in C++20 with LRU/LFU eviction, hybrid TTL expiration, and empirical benchmarks.

## Functional Requirements

### Core Cache API & Type Safety
- [ ] **API-01**: `Cache` is parameterized over `Key` and `Value` types and constrained by C++20 `concepts` (e.g., `HashableKey` requiring `std::hash<Key>` and `std::equality_comparable<Key>`).
- [ ] **API-02**: `put(key, value)` inserts or updates an entry in O(1) average time, supporting move semantics and optional per-entry TTL.
- [ ] **API-03**: `get(key)` returns `std::optional<Value>` in O(1) average time, returning `std::nullopt` on miss or expired entry.
- [ ] **API-04**: `erase(key)` removes an entry if present and returns `bool` indicating whether removal occurred.
- [ ] **API-05**: `contains(key)` checks existence without returning the value (and respects TTL expiration).
- [ ] **API-06**: `size()`, `capacity()`, and `clear()` report and manage cache occupancy.

### Eviction Policies (DSA)
- [ ] **EVICT-01**: **LRU Policy** evicts the least recently accessed/inserted key when capacity is reached, in **O(1)** time using a hash map + doubly linked list.
- [ ] **EVICT-02**: **LFU Policy** evicts the key with the lowest access frequency when capacity is reached, breaking ties by **LRU** within that frequency bucket, in **O(1)** time using frequency-indexed doubly linked lists.
- [ ] **EVICT-03**: Policy interface/concept allows swapping eviction strategies cleanly at compile time (zero virtual-dispatch overhead) or via clean template composition.

### TTL Expiration
- [ ] **TTL-01**: Entries support an optional Time-To-Live (`std::chrono::steady_clock::duration`), with optional cache-wide default TTL and per-`put` override.
- [ ] **TTL-02**: **Lazy expiration** invalidates and removes expired entries on `get` / `contains` / `put` before returning or evicting.
- [ ] **TTL-03**: **Optional background reaper** uses C++20 `std::jthread` and `std::stop_token` to periodically purge expired entries without blocking shutdown.

### Concurrency & Sharding
- [ ] **CONC-01**: Sharded cache partitions keys across `N` independent shards (defaulting to a power of two / hardware-concurrency-aware count) using key hash mixing.
- [ ] **CONC-02**: Each shard synchronizes access safely (no data races under concurrent `get`/`put`/`erase`/reaper).
- [ ] **CONC-03**: Single-key operations never acquire multiple shard locks, preventing deadlocks by construction.

### Telemetry, CLI & Portfolio Deliverables
- [ ] **OBS-01**: Thread-safe telemetry counters track `hits`, `misses`, `evictions`, and `expirations`.
- [ ] **CLI-01**: Small interactive CLI demo executable demonstrating LRU, LFU, TTL, and stats.
- [ ] **BENCH-01**: Google Benchmark suite measuring single-thread throughput, multi-thread scaling (1 to `N` threads), and LRU vs. LFU vs. TTL overhead.
- [ ] **DOC-01**: Professional `README.md` with architecture diagram, build/test instructions, benchmark results, and design trade-offs.

## Non-Functional Requirements

- **NFR-01 (C++ Standard):** Strict C++20 (`-std=c++20` / `/std:c++20`) with high warning levels (`-Wall -Wextra -Wpedantic` / `/W4`) and zero warnings in project code.
- **NFR-02 (Time Complexity):** `get`, `put`, and `erase` must be O(1) average time for both LRU and LFU.
- **NFR-03 (Memory Safety):** Zero memory leaks or undefined behavior (verified with AddressSanitizer/UBSan or clean RAII ownership).
- **NFR-04 (Thread Safety):** Zero data races under concurrent stress tests (verified with ThreadSanitizer where supported and multi-threaded stress suites).
- **NFR-05 (Educational Clarity):** Clean, well-commented headers explaining *why* data structures and synchronization choices are made.

## v2 / Future Scope (Deferred)
- **FUT-01**: Heterogeneous lookup (`std::string_view` queries on `std::string` keys) to eliminate temporary allocations.
- **FUT-02**: S3-FIFO / W-TinyLFU advanced admission/eviction policy.
- **FUT-03**: Persistence / snapshot serialization or TCP server wrapper.

## Traceability

| Requirement | Phase | Status |
|---|---|---|
| API-01..06, NFR-01 | Phase 1: Project Foundation & Core Concepts | Pending |
| EVICT-01, NFR-02 | Phase 2: O(1) LRU Cache Engine | Pending |
| EVICT-02, EVICT-03 | Phase 3: O(1) LFU Cache Engine | Pending |
| TTL-01..03 | Phase 4: Hybrid TTL Expiration & jthread Reaper | Pending |
| CONC-01..03, OBS-01, NFR-04 | Phase 5: Sharded Concurrency & Telemetry | Pending |
| BENCH-01, CLI-01, DOC-01 | Phase 6: Benchmarks, CLI Demo & Portfolio Polish | Pending |
