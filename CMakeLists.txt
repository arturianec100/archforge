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

if(CMAKE_BUILD_TYPE STREQUAL "Release")
  set(_af_stacktrace_backend_default noop)
elseif(EMSCRIPTEN)
  set(_af_stacktrace_backend_default emscripten)
else()
  set(_af_stacktrace_backend_default boost)
endif()
set(ARF_STACKTRACE_BACKEND "${_af_stacktrace_backend_default}" CACHE STRING "Stacktrace backend")
set_property(CACHE ARF_STACKTRACE_BACKEND PROPERTY STRINGS boost emscripten noop)
unset(_af_stacktrace_backend_default)

if(NOT ARF_STACKTRACE_BACKEND STREQUAL "boost"
    AND NOT ARF_STACKTRACE_BACKEND STREQUAL "emscripten"
    AND NOT ARF_STACKTRACE_BACKEND STREQUAL "noop")
  message(FATAL_ERROR
    "Invalid ARF_STACKTRACE_BACKEND='${ARF_STACKTRACE_BACKEND}'. Allowed values: boost, emscripten, noop.")
endif()
if(ARF_STACKTRACE_BACKEND STREQUAL "boost" AND EMSCRIPTEN)
  message(FATAL_ERROR
    "ARF_STACKTRACE_BACKEND=boost is only supported for native builds. Allowed values on Emscripten: emscripten, noop.")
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
# Build configuration
# ---------------------------------------------------------------------------
option(AF_BUILD_TESTS "Build the tests from tests/ (run with ctest)" OFF)
option(AF_RENDERER_COMPATIBILITY "Build the compatibility renderer (SDL3 + RmlUi, OpenGL 3 / WebGL2); OFF = headless" ON)
option(ARF_STRIP_MESSAGES "Remove message strings from the build (for release wasm)" OFF)
option(ARF_PRINT_STACKTRACE_IN_FAILED_CHECKS "Print a stack trace in failed checks (debug presets)" OFF)

# Named compile-time log level. spdlog expects numeric levels, so the name is
# translated to SPDLOG_ACTIVE_LEVEL (0 = TRACE ... 6 = OFF), which the engine
# target uses for its compile definition.
set(ARF_LOG_ACTIVE_LEVEL "WARN" CACHE STRING "Compile-time log level")
set_property(CACHE ARF_LOG_ACTIVE_LEVEL PROPERTY STRINGS TRACE DEBUG INFO WARN ERR CRITICAL OFF)

set(_arf_log_level_names TRACE DEBUG INFO WARN ERR CRITICAL OFF)
list(FIND _arf_log_level_names "${ARF_LOG_ACTIVE_LEVEL}" _arf_log_level_index)
if(_arf_log_level_index EQUAL -1)
  message(FATAL_ERROR
    "Invalid ARF_LOG_ACTIVE_LEVEL='${ARF_LOG_ACTIVE_LEVEL}'. "
    "Allowed values: TRACE, DEBUG, INFO, WARN, ERR, CRITICAL, OFF.")
endif()
set(SPDLOG_ACTIVE_LEVEL "${_arf_log_level_index}" CACHE STRING
  "Compile-time spdlog active level (derived from ARF_LOG_ACTIVE_LEVEL)" FORCE)
unset(_arf_log_level_names)
unset(_arf_log_level_index)

if(EMSCRIPTEN AND CMAKE_BUILD_TYPE STREQUAL "Release")
  set(ARF_STRIP_MESSAGES ON)
else()
  set(ARF_STRIP_MESSAGES OFF)
endif()

if(ARF_STRIP_MESSAGES)
  add_compile_definitions(ARF_STRIP_MESSAGES)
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

include("${CMAKE_CURRENT_LIST_DIR}/cmake/Functions.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/cmake/Dependencies.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/cmake/Targets.cmake")

# ---------------------------------------------------------------------------
# Project targets
# ---------------------------------------------------------------------------
add_subdirectory("engine")
add_subdirectory("editor")
add_subdirectory("spikes/reflection_stack")

# Tests are opt-in (AF_BUILD_TESTS): one executable, run with ctest
if(AF_BUILD_TESTS)
  enable_testing()
  add_subdirectory("tests")
endif()
