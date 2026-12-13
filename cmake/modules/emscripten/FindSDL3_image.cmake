#[[
	Find module for SDL3_image when compiling with Emscripten.

	The Emscripten SDK has no sdl3_image port. cmake/Dependencies.cmake builds
	SDL3_image from thirdparty/SDL_image on this platform, which creates the
	SDL3_image::SDL3_image target before any find_package(SDL3_image) call
	(e.g. the one made by RmlUi). This module just reports that target; it must
	never inject a --use-port=sdl3_image flag.

	Output variables:
		SDL3_image_FOUND
		SDL3_image_VERSION

	Resulting targets (created by the vendored build, not by this module):
		SDL3_image::SDL3_image
]]
if(TARGET SDL3_image::SDL3_image)
  set(SDL3_image_FOUND TRUE)
  set(SDL3_image_VERSION "vendored")
endif()
