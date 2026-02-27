cmake_minimum_required(VERSION 3.16)
project(qraffle_state_migrator LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(qraffle_state_migrator
    src/main.cpp
)

target_include_directories(qraffle_state_migrator PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# For large object sizes / file offsets on some platforms
if (MSVC)
    target_compile_options(qraffle_state_migrator PRIVATE /W4)
else()
    target_compile_options(qraffle_state_migrator PRIVATE -Wall -Wextra -Wpedantic)
endif()