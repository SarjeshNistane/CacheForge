cmake_minimum_required(VERSION 3.20)
project(CacheForge VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(CACHEFORGE_BUILD_TESTS "Build CacheForge unit tests" ON)
option(CACHEFORGE_BUILD_BENCHMARKS "Build CacheForge benchmarks" ON)

# Header-only core library
add_library(cacheforge INTERFACE)
add_library(cacheforge::cacheforge ALIAS cacheforge)
target_include_directories(cacheforge INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
target_compile_features(cacheforge INTERFACE cxx_std_20)

# Strict warning flags for CacheForge targets
add_library(cacheforge_warnings INTERFACE)
if(MSVC)
    target_compile_options(cacheforge_warnings INTERFACE /W4)
else()
    target_compile_options(cacheforge_warnings INTERFACE -Wall -Wextra -Wpedantic)
endif()

include(FetchContent)

if(CACHEFORGE_BUILD_TESTS)
    enable_testing()
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    FetchContent_Declare(
        googletest
        URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.tar.gz
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    FetchContent_MakeAvailable(googletest)
    include(GoogleTest)

    function(cacheforge_add_test target_name source_file)
        if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${source_file}")
            add_executable(${target_name} "${source_file}")
            target_link_libraries(${target_name} PRIVATE
                cacheforge::cacheforge
                cacheforge_warnings
                GTest::gtest_main
            )
            gtest_discover_tests(${target_name})
        endif()
    endfunction()

    cacheforge_add_test(smoke_test tests/smoke_test.cpp)
    cacheforge_add_test(policy_test tests/policy_test.cpp)
    cacheforge_add_test(ttl_stats_test tests/ttl_stats_test.cpp)
    cacheforge_add_test(sharded_cache_test tests/sharded_cache_test.cpp)
endif()

if(CACHEFORGE_BUILD_BENCHMARKS)
    set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
    set(BENCHMARK_ENABLE_GTEST_TESTS OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(
        benchmark
        URL https://github.com/google/benchmark/archive/refs/tags/v1.9.1.tar.gz
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    FetchContent_MakeAvailable(benchmark)

    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/benchmarks/cache_benchmarks.cpp")
        add_executable(cache_benchmarks benchmarks/cache_benchmarks.cpp)
        target_link_libraries(cache_benchmarks PRIVATE
            cacheforge::cacheforge
            cacheforge_warnings
            benchmark::benchmark
        )
    endif()
endif()

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/examples/cli_demo.cpp")
    add_executable(cli_demo examples/cli_demo.cpp)
    target_link_libraries(cli_demo PRIVATE
        cacheforge::cacheforge
        cacheforge_warnings
    )
endif()

install(DIRECTORY include/ DESTINATION include)
