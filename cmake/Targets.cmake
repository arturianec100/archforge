# ---------------------------------------------------------------------------
# Common options for all project targets
# ---------------------------------------------------------------------------
option(AF_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
option(AF_ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer (native builds only)" OFF)

add_library(af_common_options INTERFACE)
target_compile_features(af_common_options INTERFACE cxx_std_20)
target_compile_options(af_common_options INTERFACE
  $<$<COMPILE_LANGUAGE:CXX>:-Wall -Wextra -Wshadow -Wnon-virtual-dtor>
)

if(AF_WARNINGS_AS_ERRORS)
  target_compile_options(af_common_options INTERFACE -Werror)
endif()

if(AF_ENABLE_SANITIZERS AND NOT EMSCRIPTEN)
  set(af_sanitizer_flags -fsanitize=address,undefined -fno-omit-frame-pointer)
  target_compile_options(af_common_options INTERFACE ${af_sanitizer_flags})
  target_link_options(af_common_options INTERFACE ${af_sanitizer_flags})
  unset(af_sanitizer_flags)
endif()

# ---------------------------------------------------------------------------
# SDL3 bundle
# ---------------------------------------------------------------------------
add_library(af_sdl_all INTERFACE)
target_link_libraries(af_sdl_all INTERFACE
  SDL3::SDL3
  SDL3_ttf::SDL3_ttf
  SDL3_image::SDL3_image
  SDL3_mixer::SDL3_mixer
)

# ---------------------------------------------------------------------------
# RmlUi platform/renderer backend (SDL3 + OpenGL 3)
#
# Compiled as our own library instead of patching RmlUi's targets, so the
# choice of SDL version and GL loader lives in one place.
# ---------------------------------------------------------------------------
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
  af_sdl_all
)

if(EMSCRIPTEN)
  target_link_options(af_rmlui_backend PUBLIC -sMAX_WEBGL_VERSION=2)
else()
  target_link_libraries(af_rmlui_backend PUBLIC OpenGL::GL)
endif()

unset(AF_RMLUI_BACKENDS_DIR)
