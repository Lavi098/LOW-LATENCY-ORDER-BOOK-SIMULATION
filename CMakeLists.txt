cmake_minimum_required(VERSION 3.10)
project(low_latency_orderbook LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Add include dir so headers like "order_book.hpp" and "spsc_ring.hpp" are found
include_directories(${PROJECT_SOURCE_DIR}/include)

# Common compile flags
add_compile_options(-Wall -Wextra -Werror)

# Phase2 tests target
add_executable(phase2_tests
    tests/phase2_tests.cpp
    src/order_book.cpp
)
target_include_directories(phase2_tests PRIVATE ${PROJECT_SOURCE_DIR}/include)

# Ingest demo target
add_executable(ingest_demo
    src/ingest.cpp
    src/order_book.cpp
)
target_include_directories(ingest_demo PRIVATE ${PROJECT_SOURCE_DIR}/include)
target_link_libraries(ingest_demo PRIVATE pthread)