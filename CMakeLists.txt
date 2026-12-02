cmake_minimum_required(VERSION 3.20)

project(SPF LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Eigen3 REQUIRED CONFIG)

add_library(spf_headers INTERFACE)
target_include_directories(spf_headers INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(spf_headers INTERFACE Eigen3::Eigen)

add_executable(spf src/main.cpp)
target_link_libraries(spf PRIVATE spf_headers)

option(SPF_BUILD_PLOTS "Build the ImPlot viewer example" OFF)
if(SPF_BUILD_PLOTS)
    add_subdirectory(examples)
endif()

include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

option(SPF_BUILD_BENCHMARKS "Build the FFT benchmark against Eigen" OFF)
if(SPF_BUILD_BENCHMARKS)
    add_executable(fft_benchmark benchmarks/fft_benchmark.cpp)
    target_link_libraries(fft_benchmark PRIVATE spf_headers)
endif()
