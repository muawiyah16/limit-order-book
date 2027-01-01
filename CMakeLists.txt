cmake_minimum_required(VERSION 3.20)
project(LimitOrderBook CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_compile_options(-Wall -Wextra -Werror -pedantic-errors -Wshadow -Wconversion -Wsign-conversion)

add_executable(benchmark limit_order_book.cpp)
add_executable(run_tests tests.cpp)
