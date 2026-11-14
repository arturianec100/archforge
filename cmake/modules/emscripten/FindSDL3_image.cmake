#[[
	Custom find module for SDL3_image for Emscripten compilation.

	Input variables:
		SDL3_image_FORMATS    comma-separated list of formats, default "png,jpg,tga"

	Output variables:
		SDL3_image_FOUND
		SDL3_image_VERSION

	Resulting targets:
		SDL3_image::SDL3_image
]]
include(EmscriptenPorts)

if(NOT DEFINED SDL3_image_FORMATS)
  set(SDL3_image_FORMATS "png,jpg,tga")
endif()

af_emscripten_port(SDL3_image PORT sdl3_image OPTIONS "formats=${SDL3_image_FORMATS}")
