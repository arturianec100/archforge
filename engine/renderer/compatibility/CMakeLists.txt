# ---------------------------------------------------------------------------
# archforge::renderer_compatibility
#
# Compatibility renderer: SDL3 + RmlUi on OpenGL 3 (desktop) and WebGL2 (Emscripten).
# Added by engine/CMakeLists.txt only when AF_RENDERER_COMPATIBILITY=ON, its
# sources are excluded from the core glob there. Dependencies come from
# ---------------------------------------------------------------------------

# RmlUi platform/renderer backend (SDL3 + OpenGL 3)
#
# Compiled as our own library instead of patching RmlUi's targets, so the
# choice of SDL version and GL loader lives in one place.
set(AF_RMLUI_BACKENDS_DIR "${PROJECT_SOURCE_DIR}/thirdparty/RmlUi/Backends")

add_library(af_rmlui_backend STATIC
  "${AF_RMLUI_BACKENDS_DIR}/RmlUi_Platform_SDL.cpp"
  "${AF_RMLUI_BACKENDS_DIR}/RmlUi_Renderer_GL3.cpp"
)
target_include_directories(af_rmlui_backend SYSTEM PUBLIC "${AF_RMLUI_BACKENDS_DIR}")
target_compile_definitions(af_rmlui_backend PUBLIC RMLUI_SDL_VERSION_MAJOR=3)
target_link_libraries(af_rmlui_backend PUBLIC
  rmlui_core
  rmlui_debugger
  SDL3::SDL3
  SDL3_ttf::SDL3_ttf
  SDL3_image::SDL3_image
  # SDL3_mixer is built from thirdparty/ (Emscripten) or found as a system
  # package (native), but is not linked yet. Uncomment the next line to link it.
  #SDL3_mixer::SDL3_mixer
)

if(EMSCRIPTEN)
  target_link_options(af_rmlui_backend PUBLIC -sMAX_WEBGL_VERSION=2)
else()
  target_link_libraries(af_rmlui_backend PUBLIC OpenGL::GL)
endif()

unset(AF_RMLUI_BACKENDS_DIR)

# The renderer target. INTERFACE until the first source file appears here; then
# switch to STATIC with file(GLOB_RECURSE ... CONFIGURE_DEPENDS *.cpp) and link
# af_common_options and af_no_exceptions PRIVATE.
add_library(archforge_renderer_compatibility INTERFACE)
add_library(archforge::renderer_compatibility ALIAS archforge_renderer_compatibility)
target_link_libraries(archforge_renderer_compatibility INTERFACE
  archforge::engine
  af_rmlui_backend
)
