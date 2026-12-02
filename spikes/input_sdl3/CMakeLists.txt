cmake_minimum_required(VERSION 3.20)
project(input_sdl3_spike LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

execute_process(
    COMMAND git rev-parse --short HEAD
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    OUTPUT_VARIABLE SPIKE_GIT_HASH
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
)
if(NOT SPIKE_GIT_HASH)
    set(SPIKE_GIT_HASH "nogit")
endif()

set(SPIKE_SRC src/main.cpp)

if(EMSCRIPTEN)
    add_executable(spike_web ${SPIKE_SRC})
    target_compile_definitions(spike_web PRIVATE
        SPIKE_BUILD_VERSION="${SPIKE_GIT_HASH}"
        SPIKE_SDL_EMS="emscripten_port_SDL3_release-3.4.2"
        SPIKE_SDL_NATIVE="SDL3_release-3.4.22_not_used")
    target_compile_options(spike_web PRIVATE -fno-exceptions -fno-rtti "-sUSE_SDL=3")
    # The emscripten SDL3 port is enabled with -sUSE_SDL=3 (port version 3.4.2).
    # String conversion uses only code (EMSCRIPTEN_KEEPALIVE + EM_JS + HEAPU8),
    # no -sEXPORTED_RUNTIME_METHODS for UTF8/string helpers.
    target_link_options(spike_web PRIVATE
        "-sUSE_SDL=3"
        "--shell-file=${CMAKE_CURRENT_SOURCE_DIR}/shell.html"
        "-sALLOW_MEMORY_GROWTH=1"
        "-sENVIRONMENT=web,node,worker"
    )
    set_target_properties(spike_web PROPERTIES
        SUFFIX ".html"
        OUTPUT_NAME "index"
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/web"
    )
else()
    set(SPIKE_SDL_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../thirdparty/SDL")
    set(SDL_SHARED ON CACHE BOOL "" FORCE)
    set(SDL_STATIC OFF CACHE BOOL "" FORCE)
    set(SDL_TESTS OFF CACHE BOOL "" FORCE)
    set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(SDL_X11_XTEST OFF CACHE BOOL "" FORCE)
    set(SDL_X11_XFIXES OFF CACHE BOOL "" FORCE)
    set(SDL_X11_XRANDR OFF CACHE BOOL "" FORCE)
    set(SDL_X11_XSCRNSAVER OFF CACHE BOOL "" FORCE)
    set(SDL_X11_XCURSOR OFF CACHE BOOL "" FORCE)
    add_subdirectory(${SPIKE_SDL_DIR} ${CMAKE_BINARY_DIR}/sdl_build)
    add_executable(spike_native ${SPIKE_SRC})
    target_compile_definitions(spike_native PRIVATE
        SPIKE_BUILD_VERSION="${SPIKE_GIT_HASH}"
        SPIKE_SDL_NATIVE="SDL3_release-3.4.22_commit_4efb4a0d"
        SPIKE_SDL_EMS="emscripten_port_SDL3_release-3.4.2_not_used")
    target_compile_options(spike_native PRIVATE -fno-exceptions -fno-rtti)
    target_link_libraries(spike_native PRIVATE SDL3::SDL3)
    set_target_properties(spike_native PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/build/native"
    )
endif()
