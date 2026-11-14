cmake_minimum_required(VERSION 3.25)
project(archforge LANGUAGES CXX)

if(PROJECT_SOURCE_DIR STREQUAL PROJECT_BINARY_DIR)
  message(FATAL_ERROR "In-source builds are not allowed. Use a separate build directory.")
endif()

if(EMSCRIPTEN)
  message(STATUS "Target platform: Emscripten")
else()
  message(STATUS "Target platform: native")
endif()

# ---------------------------------------------------------------------------
# Global settings
# ---------------------------------------------------------------------------
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(AF_ENABLE_LTO "Enable link-time optimization in Release builds" ON)
if(AF_ENABLE_LTO)
  include(CheckIPOSupported)
  check_ipo_supported(RESULT af_ipo_supported OUTPUT af_ipo_output LANGUAGES CXX)
  if(af_ipo_supported)
    set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)
  else()
    message(STATUS "LTO is not supported: ${af_ipo_output}")
  endif()
endif()

# ---------------------------------------------------------------------------
# Module search paths
# ---------------------------------------------------------------------------
list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake")
if(EMSCRIPTEN)
  # Find modules that replace find_package() for libraries provided by Emscripten ports
  list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake/modules/emscripten")
  list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/thirdparty/RmlUi/CMake/Modules/Emscripten")
endif()

include("${CMAKE_CURRENT_LIST_DIR}/cmake/Common.cmake")

# Tests are registered by af_add_test() (cmake/Functions.cmake) and run with ctest
enable_testing()

# ---------------------------------------------------------------------------
# Project targets
# ---------------------------------------------------------------------------
add_subdirectory("engine")
add_subdirectory("editor")
