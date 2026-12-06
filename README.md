# CacheForge

CacheForge is a small C++20 project for learning how an in-memory cache works. A cache keeps recently used data in memory so an application can avoid repeating slower work, such as a database lookup or a calculation.

The project includes a reusable cache library, a command-line demo, tests, benchmarks, and a browser demo powered by WebAssembly.

## Features

- LRU and LFU eviction policies
- Optional time-to-live (TTL) for entries
- Capacity limits by entry count or estimated size
- Shards with per-shard locking for concurrent access
- Hit, miss, eviction, and expiration statistics
- Support for move-only values through `take()`

## Build and test

You need a C++20 compiler and CMake. GoogleTest and Google Benchmark are downloaded by CMake when their targets are enabled.

On Windows with MinGW:

```powershell
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

Run the command-line demo with:

```powershell
.\build\cli_demo.exe
```

The demo supports `put`, `get`, `erase`, `stats`, and switching between LRU and LFU.

## Try the browser demo

The browser demo lets you add and retrieve entries, set TTL values, choose an eviction policy, and run a sample workload. GitHub Actions compiles the C++ cache to WebAssembly and publishes the `web` folder to GitHub Pages.

## Benchmarks

Build and run the benchmark target with:

```powershell
.\build\cache_benchmarks.exe --benchmark_min_time=0.1s
```

Benchmark results depend on the machine, compiler, and workload. Use them to compare configurations on your own system rather than as universal performance claims.

## Example

```cpp
#include <memory>
#include <string>

#include "cacheforge/cache.hpp"

cacheforge::LRUCache<std::string, std::unique_ptr<int>> cache(
    cacheforge::CacheConfig{.capacity = 16, .num_shards = 4});

cache.put("answer", std::make_unique<int>(42));
auto answer = cache.take("answer");
```

## Project layout

- `include/cacheforge/` — cache implementation
- `tests/` — unit tests
- `examples/` — command-line demo
- `benchmarks/` — performance benchmarks
- `wasm/` and `web/` — WebAssembly browser demo

## Development note

AI tools assisted with parts of the implementation and documentation.
