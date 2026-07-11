cmake_minimum_required(VERSION 3.20)
project(msfs_state_keeper_addon_core LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(state_keeper_core
    Sources/Core/ProfileCodec.cpp
    Sources/Core/StateKeeperEngine.cpp
    Sources/Core/StateKeeperTypes.cpp
)
target_include_directories(state_keeper_core PUBLIC Sources/Core)

if(MSVC)
    target_compile_options(state_keeper_core PRIVATE /W4 /permissive-)
else()
    target_compile_options(state_keeper_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

enable_testing()
add_executable(state_keeper_core_tests Tests/core_tests.cpp)
target_link_libraries(state_keeper_core_tests PRIVATE state_keeper_core)
add_test(NAME state_keeper_core_tests COMMAND state_keeper_core_tests)
