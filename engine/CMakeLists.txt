# ---------------------------------------------------------------------------
# archforge::engine
#
# A single static library. Every .cpp under engine/ is collected by glob, so a
# module is just a subfolder with sources (engine/<module>/*.cpp, *.h, *.hpp)
# and needs no CMake changes. Headers are included from the repository root:
#   #include "engine/<module>/<name>.h"
#
# Renderer backends are the exception: engine/renderer/<backend>/ is excluded
# from the core and built as a separate target by its own CMakeLists.txt.
# Only renderer/renderer.h (the interface) and renderer/null/ (the headless
# backend, no dependencies) belong to the core.
# ---------------------------------------------------------------------------
file(GLOB_RECURSE AF_ENGINE_SOURCES CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp"
)
list(FILTER AF_ENGINE_SOURCES EXCLUDE REGEX "/renderer/(compatibility|advanced)/")

add_library(archforge_engine STATIC ${AF_ENGINE_SOURCES})
add_library(archforge::engine ALIAS archforge_engine)

target_include_directories(archforge_engine PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(archforge_engine PUBLIC cxx_std_20)
target_compile_definitions(archforge_engine PUBLIC SPDLOG_ACTIVE_LEVEL=${SPDLOG_ACTIVE_LEVEL})
target_link_libraries(archforge_engine
  PRIVATE
    Boost::headers
    af_stacktrace
  PUBLIC
    af_reflect
    af_spdlog
    EnTT::EnTT
    tl::expected
  PRIVATE
    af_common_options
    af_no_exceptions
)

# Renderer backends with their own dependencies and targets
if(AF_RENDERER_COMPATIBILITY)
  add_subdirectory(renderer/compatibility)
endif()

# Check groups registered by arf_check_group() in cmake/Functions.cmake.
# PUBLIC applies the definitions to the engine sources and to its consumers.
get_property(AF_CHECK_GROUPS GLOBAL PROPERTY ARF_CHECK_GROUPS)
foreach(group IN LISTS AF_CHECK_GROUPS)
  target_compile_definitions(archforge_engine PUBLIC
    ARF_CHECK_${group}=$<BOOL:${ARF_CHECK_${group}}>)
endforeach()

target_compile_definitions(archforge_engine PUBLIC
  $<$<BOOL:${ARF_STRIP_MESSAGES}>:ARF_STRIP_MESSAGES>
  $<$<BOOL:${ARF_PRINT_STACKTRACE_IN_FAILED_CHECKS}>:ARF_PRINT_STACKTRACE_IN_FAILED_CHECKS>
)
