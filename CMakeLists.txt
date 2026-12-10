cmake_minimum_required(VERSION 3.16)
project(clurimg LANGUAGES CXX)

find_package(Threads REQUIRED)

add_library(clurimg clurimg.cpp)
add_library(clurimg::clurimg ALIAS clurimg)
target_compile_features(clurimg PUBLIC cxx_std_17)
target_include_directories(clurimg PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(clurimg PRIVATE Threads::Threads)
target_include_directories(clurimg SYSTEM PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/third_party")

option(CLURIMG_BUILD_DEMO "Build the WebAssembly demo with clang++ and wasm-ld" OFF)
if(CLURIMG_BUILD_DEMO)
    find_program(CLURIMG_WASM_CLANG NAMES clang++)
    if(NOT CLURIMG_WASM_CLANG)
        message(FATAL_ERROR "Clang with WebAssembly support is required for the demo")
    endif()
    set(demo_output "${CMAKE_CURRENT_BINARY_DIR}/demo")
    add_custom_command(
        OUTPUT "${demo_output}/clurimg.wasm"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${demo_output}"
        COMMAND "${CLURIMG_WASM_CLANG}" --target=wasm32 -std=c++17 -O3 -ffp-contract=off
                -nostdlib -Wl,--no-entry,--export=recolor_rgba,--export=__heap_base,--export-memory
                "${CMAKE_CURRENT_SOURCE_DIR}/demo/wasm.cpp" -o "${demo_output}/clurimg.wasm"
        DEPENDS demo/wasm.cpp recolor_pixels.hpp
        VERBATIM
    )
    add_custom_target(clurimg_demo ALL
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                "${CMAKE_CURRENT_SOURCE_DIR}/demo/index.html"
                "${CMAKE_CURRENT_SOURCE_DIR}/demo/demo.js"
                "${CMAKE_CURRENT_SOURCE_DIR}/demo/clurimg-wasm.mjs"
                "${CMAKE_CURRENT_SOURCE_DIR}/demo/demo.css" "${demo_output}"
        DEPENDS "${demo_output}/clurimg.wasm"
        VERBATIM
    )
endif()
