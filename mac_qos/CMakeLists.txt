cmake_minimum_required(VERSION 3.16)
project(mac_qos LANGUAGES CXX)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    message(FATAL_ERROR "qos_bench requires macOS pthread APIs.")
endif()

add_executable(qos_bench qos_bench.cpp)
set_target_properties(qos_bench PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED YES
    CXX_EXTENSIONS NO
)
target_compile_options(qos_bench PRIVATE -Wall -Wextra)

add_executable(spsc_bench spsc_bench.cpp)
set_target_properties(spsc_bench PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED YES
    CXX_EXTENSIONS NO
)
target_compile_options(spsc_bench PRIVATE -Wall -Wextra)

if(CMAKE_OSX_ARCHITECTURES STREQUAL "arm64" OR
   (NOT CMAKE_OSX_ARCHITECTURES AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(arm64|aarch64)$"))
    add_executable(vector_bench vector_bench.cpp)
    set_target_properties(vector_bench PROPERTIES
        CXX_STANDARD 17
        CXX_STANDARD_REQUIRED YES
        CXX_EXTENSIONS NO
    )
    target_compile_options(vector_bench PRIVATE -Wall -Wextra)
endif()
