#[[
	Find module for SDL3_mixer when compiling with Emscripten.

	The Emscripten SDK has no sdl3_mixer port. cmake/Dependencies.cmake builds
	SDL3_mixer from thirdparty/SDL_mixer on this platform, which creates the
	SDL3_mixer::SDL3_mixer target. This module just reports that target; it must
	never inject a --use-port=sdl3_mixer flag.

	Output variables:
		SDL3_mixer_FOUND
		SDL3_mixer_VERSION

	Resulting targets (created by the vendored build, not by this module):
		SDL3_mixer::SDL3_mixer
]]
if(TARGET SDL3_mixer::SDL3_mixer)
  set(SDL3_mixer_FOUND TRUE)
  set(SDL3_mixer_VERSION "vendored")
endif()
