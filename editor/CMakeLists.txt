# ---------------------------------------------------------------------------
# archforge::editor (desktop only for now)
# ---------------------------------------------------------------------------
if(EMSCRIPTEN)
  message(STATUS "archforge_editor: skipped for Emscripten")
  return()
endif()

af_add_executable(archforge_editor
  src/main.cpp
)
add_executable(archforge::editor ALIAS archforge_editor)

target_link_libraries(archforge_editor PRIVATE archforge::engine)
