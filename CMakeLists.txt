cmake_minimum_required(VERSION 3.28)
project(mlq_scheduler VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(GTest CONFIG REQUIRED)

add_library(mlq_warnings INTERFACE)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(mlq_warnings INTERFACE -Wall -Wextra -Wpedantic)
elseif(MSVC)
    target_compile_options(mlq_warnings INTERFACE /W4)
endif()

# Core library target
add_library(mlq_core STATIC
    src/ready_queue.cpp
    src/multi_level_queue.cpp
    src/scheduling_strategy.cpp
    src/scheduler_observer.cpp
    src/simulation_reporter.cpp
    src/mlq_builder.cpp
    src/mlq_scheduler.cpp
)
target_include_directories(mlq_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)
target_link_libraries(mlq_core PRIVATE mlq_warnings)

# MinGW libstdc++ requires stdc++exp for C++23 <print>, and static runtime avoids DLL mismatches on Windows
if(MINGW)
    target_link_libraries(mlq_core PUBLIC stdc++exp)
    target_link_options(mlq_core PUBLIC -static)
endif()

add_executable(tubes main.cpp)
target_link_libraries(tubes PRIVATE mlq_core mlq_warnings)

enable_testing()
include(GoogleTest)

add_executable(mlq_tests
    tests/test_ready_queue.cpp
    tests/test_multi_level_queue.cpp
    tests/test_mlq_scheduler.cpp
    tests/test_design_patterns.cpp
)
target_link_libraries(mlq_tests PRIVATE
    mlq_core
    mlq_warnings
    GTest::gtest_main
)

gtest_discover_tests(mlq_tests)
