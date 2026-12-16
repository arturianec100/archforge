# ---------------------------------------------------------------------------
# archforge::editor (desktop only for now)
# ---------------------------------------------------------------------------
if(EMSCRIPTEN)
  message(STATUS "archforge_editor: skipped for Emscripten")
  return()
endif()

af_add_executable(archforge_editor
  main.cpp
)
add_executable(archforge::editor ALIAS archforge_editor)
target_compile_definitions(archforge_editor PRIVATE
        PROJECT_ROOT_DIR="${CMAKE_SOURCE_DIR}")

target_link_libraries(archforge_editor PRIVATE archforge::engine)
