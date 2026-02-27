cmake_minimum_required(VERSION 3.20)
project(qraffle_state_migrator LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(qraffle_state_migrator
  src/main.cpp
)

target_include_directories(qraffle_state_migrator PRIVATE include)

# Keep binary small and deterministic
if (MSVC)
  target_compile_options(qraffle_state_migrator PRIVATE /W4 /permissive-)
else()
  target_compile_options(qraffle_state_migrator PRIVATE -Wall -Wextra -Wpedantic)
endif()
