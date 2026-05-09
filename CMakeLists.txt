cmake_minimum_required(VERSION 3.16)
project(fim_bench CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

add_compile_options(-Wall -Wextra -Wpedantic)
add_compile_options($<$<CONFIG:Release>:-O3>)
add_compile_options($<$<CONFIG:Release>:-march=native>)

find_package(Threads REQUIRED)

include_directories(include)

add_executable(fim_bench
    src/main.cpp
    src/dataset.cpp
    src/apriori.cpp
    src/zhang_apriori.cpp
    src/apriori_vertical.cpp
    src/apriori_parallel.cpp
)

target_link_libraries(fim_bench PRIVATE Threads::Threads)
