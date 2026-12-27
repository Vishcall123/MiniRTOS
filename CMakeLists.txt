cmake_minimum_required(VERSION 3.20)

project(MiniRTOS VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_compile_options(-Wall -Wextra -Wpedantic)

# Scheduler library
add_library(Scheduler STATIC
    src/Scheduler.cpp
)

target_include_directories(Scheduler PUBLIC src)

# Main application
add_executable(MiniRTOS src/main.cpp)
target_link_libraries(MiniRTOS PRIVATE Scheduler)

# GoogleTest
enable_testing()

find_package(GTest REQUIRED)

add_executable(SchedulerTests
    tests/SchedulerTests.cpp
)

target_link_libraries(SchedulerTests PRIVATE
    Scheduler
    GTest::gtest_main
)

include(GoogleTest)
gtest_discover_tests(SchedulerTests)