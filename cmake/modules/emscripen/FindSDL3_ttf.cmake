#[[
	Custom find module for SDL3_ttf for Emscripten compilation.

	Output variables:
		SDL3_ttf_FOUND
		SDL3_ttf_VERSION

	Resulting targets:
		SDL3_ttf::SDL3_ttf
]]
include(EmscriptenPorts)

af_emscripten_port(SDL3_ttf PORT sdl3_ttf)
