#[[
	Custom find module for SDL3_mixer for Emscripten compilation.

	Output variables:
		SDL3_mixer_FOUND
		SDL3_mixer_VERSION

	Resulting targets:
		SDL3_mixer::SDL3_mixer
]]
include(EmscriptenPorts)

af_emscripten_port(SDL3_mixer PORT sdl3_mixer)
