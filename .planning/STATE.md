# Project State: CacheForge

## Project Reference

See: `.planning/PROJECT.md` (updated 2026-12-06)

**Core value:** O(1) thread-safe in-memory caching in C++20 with LRU/LFU eviction, hybrid TTL expiration, and empirical benchmarks.
**Current focus:** Project initialized. Ready to plan Phase 1 (Project Foundation & Core Concepts).

## Current Position

- **Milestone:** M1 — Core Single-Threaded Engine
- **Phase:** 0 of 6 (Initialization complete)
- **Next Step:** Run `/gsd-plan-phase 1` to create the detailed execution plan for Phase 1.

## Key Decisions Recorded

- C++20 library + small CLI demo + Google Benchmark suite
- Generic `Cache<K, V>` template API constrained by C++20 `concepts`
- Sharded/striped locking (`N` shards) for multi-core concurrency
- Hybrid TTL expiration (lazy on access + optional `std::jthread` reaper)
- CMake + GoogleTest + Google Benchmark (`FetchContent`)

## Environment Notes

- `git` 2.56.0 and MSYS2 `g++` 16.2.0 are available on PATH.
- `cmake` was not found on the default PowerShell `PATH` during initialization; Phase 1 should locate or install CMake (e.g. MSYS2 pacman or winget) before building.
