cmake_minimum_required(VERSION 3.20)
project(MXPF VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(MXPF STATIC

)

target_include_directories(MXPF PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)

if(MSVC)
    target_compile_options(MXPF PRIVATE /W4 /wx)
else()
    target_compile_options(MXPF PRIVATE -Wall -Wextra -Wpedantic)
endif()