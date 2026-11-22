cmake_minimum_required(VERSION 3.20)

project(SPF LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_executable(spf src/main.cpp)
target_include_directories(spf PRIVATE "${PROJECT_SOURCE_DIR}/include")

include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
