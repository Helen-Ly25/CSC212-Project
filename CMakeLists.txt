cmake_minimum_required(VERSION 3.14)
project(dupfinder CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

add_library(dupfinder_lib STATIC
    src/file_scanner.cpp src/hash_map.cpp src/file_utils.cpp src/duplicate_finder.cpp
    src/cuckoo_filter.cpp src/fingerprint_cache.cpp src/simhash.cpp src/bk_tree.cpp src/union_find.cpp src/near_dup_grouping.cpp
    src/pipeline.cpp src/brute_force.cpp src/baselines.cpp)
# Both folders, so "dupfinder/bk_tree.hpp" and "union_find.h" style includes work.
target_include_directories(dupfinder_lib PUBLIC include include/dupfinder)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(dupfinder_lib PUBLIC -Wall -Wextra)
endif()

add_executable(dupfinder apps/main.cpp)
add_executable(make_dataset apps/make_dataset.cpp)
add_executable(benchmark apps/benchmark.cpp)
add_executable(run_tests tests/run_tests.cpp)
foreach(program dupfinder make_dataset benchmark run_tests)
    target_link_libraries(${program} dupfinder_lib)
endforeach()

enable_testing()
add_test(NAME run_tests COMMAND run_tests)
