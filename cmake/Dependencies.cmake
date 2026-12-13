# Third-party libraries are git submodules in thirdparty/ and are built from
# source when needed. After cloning, run:
#   git submodule update --init --recursive
# (--recursive is required: SDL_image and SDL_ttf bring their own submodules.)

# Fails with a clear message when a submodule has not been initialized.
function(af_require_submodule dir)
  if(NOT EXISTS "${dir}/CMakeLists.txt")
    message(FATAL_ERROR
      "Submodule '${dir}' is empty or missing.\n"
      "Run: git submodule update --init --recursive")
  endif()
endfunction()

# ---------------------------------------------------------------------------
# spdlog
# ---------------------------------------------------------------------------
af_require_submodule("${PROJECT_SOURCE_DIR}/thirdparty/spdlog")

set(SPDLOG_USE_STD_FORMAT ON)
set(SPDLOG_BUILD_EXAMPLE OFF)
set(SPDLOG_BUILD_TESTS OFF)
set(SPDLOG_INSTALL OFF)
add_subdirectory("${PROJECT_SOURCE_DIR}/thirdparty/spdlog" SYSTEM)

add_library(af_spdlog INTERFACE)
target_link_libraries(af_spdlog INTERFACE spdlog::spdlog_header_only)
target_compile_definitions(af_spdlog INTERFACE SPDLOG_NO_EXCEPTIONS)

# ---------------------------------------------------------------------------
# EnTT
# ---------------------------------------------------------------------------
af_require_submodule("${PROJECT_SOURCE_DIR}/thirdparty/entt")
add_subdirectory("${PROJECT_SOURCE_DIR}/thirdparty/entt" SYSTEM)

# ---------------------------------------------------------------------------
# Boost (headers required by all backends; compiled Stacktrace for boost backend)
#
# Headers are provided by Boost::headers:
#   - native:     system packages, found through BoostConfig.cmake
#   - Emscripten: SDK port 'boost_headers', see cmake/modules/emscripten
# ---------------------------------------------------------------------------
if(EMSCRIPTEN)
  find_package(Boost REQUIRED MODULE)
else()
  if(ARF_STACKTRACE_BACKEND STREQUAL "boost")
    find_package(Boost REQUIRED CONFIG COMPONENTS stacktrace_backtrace)
  else()
    find_package(Boost REQUIRED CONFIG)
  endif()
endif()
message(STATUS "Boost: using ${Boost_VERSION} found by find_package")

# ---------------------------------------------------------------------------
# doctest (header-only, single header thirdparty/doctest/doctest/doctest.h)
#
# Needed only by tests. The upstream CMakeLists is not used on purpose: it adds
# targets, install rules and options that this project does not need.
# ---------------------------------------------------------------------------
if(AF_BUILD_TESTS)
  af_require_submodule("${PROJECT_SOURCE_DIR}/thirdparty/doctest")

  add_library(af_doctest INTERFACE)
  add_library(doctest::doctest ALIAS af_doctest)
  target_include_directories(af_doctest SYSTEM INTERFACE "${PROJECT_SOURCE_DIR}/thirdparty/doctest")
endif()

# ---------------------------------------------------------------------------
# Renderer dependencies: SDL3, RmlUi
#
# Not needed when no renderer with a window is built (headless: tests, server).
# ---------------------------------------------------------------------------
if(NOT AF_RENDERER_COMPATIBILITY)
  return()
endif()

# ---------------------------------------------------------------------------
# SDL3 and satellite libraries
#
# Each library is looked up with find_package() first:
#   - Emscripten: succeeds through cmake/modules/emscripten (SDK ports)
#   - native:     succeeds when the system package (libsdl3-dev etc.) exists
# A library that is not found is built from its submodule instead.
#
# If SDL3 itself is not found, it is built from source and the satellites are
# built from source too, without probing for system packages: a system
# SDL3_image would require a system SDL3 and would clash with the one built here.
# ---------------------------------------------------------------------------
set(AF_SDL3_IMAGE_FORMATS "png,jpg,tga" CACHE STRING "Image formats enabled in SDL3_image (Emscripten port only)")
set(SDL3_image_FORMATS "${AF_SDL3_IMAGE_FORMATS}") # read by the Emscripten find module

# Do not build tests, examples or install rules of the SDL libraries
set(SDL_TESTS          OFF CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY   OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES       OFF CACHE BOOL "" FORCE)
set(SDL_INSTALL        OFF CACHE BOOL "" FORCE)
set(SDLIMAGE_SAMPLES   OFF CACHE BOOL "" FORCE)
set(SDLIMAGE_INSTALL   OFF CACHE BOOL "" FORCE)
set(SDLTTF_SAMPLES     OFF CACHE BOOL "" FORCE)
set(SDLTTF_INSTALL     OFF CACHE BOOL "" FORCE)
set(SDLMIXER_EXAMPLES  OFF CACHE BOOL "" FORCE)
set(SDLMIXER_INSTALL   OFF CACHE BOOL "" FORCE)

# find_package(<package>) when SDL3 is a system package, otherwise (or when the
# package is missing) add_subdirectory(<submodule>).
function(af_use_sdl_satellite package submodule)
  if(NOT AF_SDL3_FROM_SOURCE)
    find_package(${package} QUIET)
    if(${package}_FOUND)
      message(STATUS "${package}: using ${${package}_VERSION} found by find_package")
      return()
    endif()
  endif()
  message(STATUS "${package}: building from thirdparty/${submodule}")
  af_require_submodule("${PROJECT_SOURCE_DIR}/thirdparty/${submodule}")
  add_subdirectory("${PROJECT_SOURCE_DIR}/thirdparty/${submodule}" SYSTEM)
endfunction()

find_package(SDL3 3.2 QUIET)
if(SDL3_FOUND)
  set(AF_SDL3_FROM_SOURCE FALSE)
  message(STATUS "SDL3: using ${SDL3_VERSION} found by find_package")
else()
  set(AF_SDL3_FROM_SOURCE TRUE)
  message(STATUS "SDL3: building from thirdparty/SDL")
  af_require_submodule("${PROJECT_SOURCE_DIR}/thirdparty/SDL")
  add_subdirectory("${PROJECT_SOURCE_DIR}/thirdparty/SDL" SYSTEM)
endif()

# SDL3 must be available before the satellites, they look for its targets
af_use_sdl_satellite(SDL3_image SDL_image)
af_use_sdl_satellite(SDL3_ttf   SDL_ttf)
#af_use_sdl_satellite(SDL3_mixer SDL_mixer)

if(NOT EMSCRIPTEN)
  find_package(OpenGL REQUIRED)
endif()

# ---------------------------------------------------------------------------
# RmlUi
# ---------------------------------------------------------------------------
af_require_submodule("${PROJECT_SOURCE_DIR}/thirdparty/RmlUi")

set(RMLUI_BACKEND SDL_GL3)
set(RMLUI_SDL_VERSION_MAJOR 3)
set(RMLUI_SAMPLES OFF)
set(BUILD_TESTING OFF)
add_subdirectory("${PROJECT_SOURCE_DIR}/thirdparty/RmlUi" SYSTEM)
