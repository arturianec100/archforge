#[[
	Custom find module for SDL3 for Emscripten compilation.

	Output variables:
		SDL3_FOUND
		SDL3_VERSION

	Resulting targets:
		SDL3::SDL3
]]
include(EmscriptenPorts)

af_emscripten_port(SDL3 PORT sdl3)
