cmake_minimum_required(VERSION 3.20)
project(nocturne LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    add_compile_options(-fsanitize=address -fsanitize=undefined)
    add_link_options(-fsanitize=address -fsanitize=undefined)
endif()

find_package(Threads REQUIRED)

add_executable(nocturne
    src/main.cpp
    src/cli/arg_parser.cpp
    src/core/dir_crawler.cpp
)

target_include_directories(nocturne PRIVATE include)
target_link_libraries(nocturne PRIVATE Threads::Threads)
