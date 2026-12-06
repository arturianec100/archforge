cmake_minimum_required(VERSION 3.20)
project(diligent_triangle_spike LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(EMSCRIPTEN)
    # Diligent 2.5.6's headers rely on type_traits arriving transitively.
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -include type_traits")
endif()

# No ".." paths in the spike: compute the repository root from the spike location.
get_filename_component(SPIKE_DIR "${CMAKE_CURRENT_SOURCE_DIR}" ABSOLUTE)
get_filename_component(REPO_DIR "${SPIKE_DIR}" DIRECTORY)
get_filename_component(REPO_DIR "${REPO_DIR}" DIRECTORY)

set(ASSET_FILE "${SPIKE_DIR}/assets/texture.png")

# --- SDL3 (submodule at the pinned version) ---
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SDL_INSTALL OFF CACHE BOOL "" FORCE)
set(SDL_AUDIO OFF CACHE BOOL "" FORCE)
set(SDL_CAMERA OFF CACHE BOOL "" FORCE)
set(SDL_GAMEPAD OFF CACHE BOOL "" FORCE)
set(SDL_HAPTIC OFF CACHE BOOL "" FORCE)
set(SDL_JOYSTICK OFF CACHE BOOL "" FORCE)
set(SDL_SENSOR OFF CACHE BOOL "" FORCE)
set(SDL_POWER OFF CACHE BOOL "" FORCE)
set(SDL_RENDER OFF CACHE BOOL "" FORCE)
set(SDL_X11_XTEST OFF CACHE BOOL "" FORCE)
set(SDL_X11_XFIXES OFF CACHE BOOL "" FORCE)
set(SDL_X11_XRANDR OFF CACHE BOOL "" FORCE)
set(SDL_X11_XSCRNSAVER OFF CACHE BOOL "" FORCE)
set(SDL_X11_XCURSOR OFF CACHE BOOL "" FORCE)
add_subdirectory("${REPO_DIR}/thirdparty/SDL" "${CMAKE_BINARY_DIR}/sdl_build" EXCLUDE_FROM_ALL)
if(NOT TARGET SDL3::SDL3 OR NOT TARGET SDL3::Headers)
    message(FATAL_ERROR "SDL3 submodule did not create expected CMake targets")
endif()

# --- SDL3_image, PNG only, stb backend (no external libpng) ---
set(SDLIMAGE_VENDORED ON CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(SDLIMAGE_BACKEND_STB ON CACHE BOOL "" FORCE)
set(SDLIMAGE_PNG ON CACHE BOOL "" FORCE)
set(SDLIMAGE_PNG_LIBPNG OFF CACHE BOOL "" FORCE)
set(SDLIMAGE_PNG_SAVE OFF CACHE BOOL "" FORCE)
foreach(fmt ANI AVIF BMP GIF JPG JXL LBM PCX PNM QOI SVG TGA TIF WEBP XCF XPM XV)
    set(SDLIMAGE_${fmt} OFF CACHE BOOL "" FORCE)
endforeach()
set(SDLIMAGE_TESTS OFF CACHE BOOL "" FORCE)
set(SDLIMAGE_SAMPLES OFF CACHE BOOL "" FORCE)
set(SDLIMAGE_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory("${REPO_DIR}/thirdparty/SDL_image" "${CMAKE_BINARY_DIR}/sdl_image_build" EXCLUDE_FROM_ALL)

# --- Diligent Engine (submodule at the pinned version) ---
# WebGPU is out of scope; HLSL is disabled because the spike uses GLSL sources.
set(DILIGENT_NO_WEBGPU ON CACHE BOOL "" FORCE)
set(DILIGENT_NO_HLSL ON CACHE BOOL "" FORCE)
set(DILIGENT_NO_VULKAN ON CACHE BOOL "" FORCE)
set(DILIGENT_NO_DIRECT3D11 ON CACHE BOOL "" FORCE)
set(DILIGENT_NO_DIRECT3D12 ON CACHE BOOL "" FORCE)
set(DILIGENT_NO_METAL ON CACHE BOOL "" FORCE)
set(DILIGENT_NO_ARCHIVER ON CACHE BOOL "" FORCE)
set(DILIGENT_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(DILIGENT_INSTALL_CORE OFF CACHE BOOL "" FORCE)
add_subdirectory("${REPO_DIR}/thirdparty/DiligentCore" "${CMAKE_BINARY_DIR}/diligent_build" EXCLUDE_FROM_ALL)

function(configure_spike_common target output_dir)
    target_link_libraries(${target} PRIVATE SDL3::SDL3)
    set_target_properties(${target} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${output_dir}")
    if(EMSCRIPTEN)
        target_compile_options(${target} PRIVATE -fno-exceptions -fno-rtti)
        target_link_options(${target} PRIVATE
            "-sMAX_WEBGL_VERSION=2"
            "-sALLOW_MEMORY_GROWTH=1"
            "-sINITIAL_MEMORY=32MB"
            "-sENVIRONMENT=web"
            "--shell-file=${SPIKE_DIR}/shell.html"
        )
        if(target STREQUAL "spike_baseline")
            target_compile_options(${target} PRIVATE "-sUSE_SDL=3")
            target_link_options(${target} PRIVATE "-sUSE_SDL=3")
        endif()
        set_target_properties(${target} PROPERTIES SUFFIX ".html" OUTPUT_NAME "index")
        if(target STREQUAL "spike_baseline")
            set_target_properties(${target} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${SPIKE_DIR}/build/web_baseline")
        endif()
    endif()
endfunction()

function(configure_spike_diligent target)
    target_link_libraries(${target} PRIVATE SDL3_image::SDL3_image Diligent-GraphicsEngineOpenGL-static)

    set(DILIGENT_ROOT "${REPO_DIR}/thirdparty/DiligentCore")
    set(DILIGENT_INTERFACE_DIRS
        Common/interface
        Primitives/interface
        Graphics/GraphicsEngine/interface
        Graphics/GraphicsEngineOpenGL/interface
        Graphics/GraphicsTools/interface
        Platforms/Basic/interface
        Platforms/Emscripten/interface
    )
    foreach(dir ${DILIGENT_INTERFACE_DIRS})
        if(IS_DIRECTORY "${DILIGENT_ROOT}/${dir}")
            target_include_directories(${target} PRIVATE "${DILIGENT_ROOT}/${dir}")
        endif()
    endforeach()
endfunction()

if(EMSCRIPTEN)
    # --- Baseline: SDL3 + emscripten only, clear the window to a colour ---
    add_executable(spike_baseline src/baseline.cpp)
    configure_spike_common(spike_baseline "${SPIKE_DIR}/build/web_baseline")

    # --- Diligent build: triangle + textured quad ---
    add_executable(spike_diligent src/main.cpp)
    configure_spike_common(spike_diligent "${SPIKE_DIR}/build/web")
    configure_spike_diligent(spike_diligent)
    target_link_options(spike_diligent PRIVATE
        "--preload-file=${ASSET_FILE}@assets/texture.png"
    )
else()
    add_executable(spike_native src/main.cpp)
    configure_spike_common(spike_native "${SPIKE_DIR}/build/native")
    configure_spike_diligent(spike_native)

    add_executable(spike_native_baseline src/baseline.cpp)
    configure_spike_common(spike_native_baseline "${SPIKE_DIR}/build/native_baseline")

    foreach(dir "${SPIKE_DIR}/build/native" "${SPIKE_DIR}/build/native_baseline")
        configure_file("${ASSET_FILE}" "${dir}/assets/texture.png" COPYONLY)
    endforeach()
endif()
