#[[
	Custom find module for SDL3 for Emscripten compilation.

	Output variables:
		SDL3_FOUND
		SDL3_VERSION
		SDL3_Headers_FOUND

	Resulting targets:
		SDL3::SDL3
		SDL3::Headers
]]
include(EmscriptenPorts)

af_emscripten_port(SDL3 PORT sdl3)

# SDL3_image and SDL3_mixer have no Emscripten ports and are built from
# thirdparty/. Their CMake projects require SDL3::Headers for the port's header
# search path; forward the port flags through it as well.
if(NOT TARGET SDL3::Headers)
  add_library(SDL3::Headers INTERFACE IMPORTED GLOBAL)
  target_link_libraries(SDL3::Headers INTERFACE SDL3::SDL3)
endif()
set(SDL3_Headers_FOUND TRUE)
