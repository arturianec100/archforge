# ---------------------------------------------------------------------------
# archforge_tests: all unit tests in a single executable (doctest)
#
# Added by the root CMakeLists.txt only when AF_BUILD_TESTS=ON. Sources are
# collected by glob and mirror the layout of engine/:
#   tests/main.cpp                   doctest entry point
#   tests/<module>/<name>_test.cpp   tests for engine/<module>/<name>.*
# A subset can be run directly: archforge_tests -tc="<pattern>"
# ---------------------------------------------------------------------------
file(GLOB_RECURSE AF_TEST_SOURCES CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp"
)

add_executable(archforge_tests ${AF_TEST_SOURCES})
target_link_libraries(archforge_tests PRIVATE
  archforge::engine
  doctest::doctest
  af_common_options
)

if(EMSCRIPTEN)
  set_target_properties(archforge_tests PROPERTIES SUFFIX ".js")
  target_link_options(archforge_tests PRIVATE
    -sALLOW_MEMORY_GROWTH=1
    -sEXIT_RUNTIME=1 # exit code of main() becomes the exit code of node
    -sENVIRONMENT=node
  )

  # Size report of the test binary (proxy for the whole engine, not for a game).
  # Meaningful with the size preset: cmake --build --preset size-emscripten --target size-report
  # The script maps the .js produced above to the .wasm next to it.
  add_custom_target(size-report
    COMMAND "${PROJECT_SOURCE_DIR}/scripts/size-report.mjs" "$<TARGET_FILE:archforge_tests>"
    DEPENDS archforge_tests
    USES_TERMINAL VERBATIM
  )
endif()

add_test(NAME archforge_tests COMMAND archforge_tests)