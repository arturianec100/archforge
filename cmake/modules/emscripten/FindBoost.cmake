#[[
	Custom find module for Boost for Emscripten compilation.

	Only the header-only part of Boost is provided (Emscripten SDK port
	'boost_headers'). Compiled Boost components are not available.

	Output variables:
		Boost_FOUND
		Boost_VERSION

	Resulting targets:
		Boost::headers
]]
include(EmscriptenPorts)

af_emscripten_port(Boost PORT boost_headers MAJOR 1 VERSION 1.83.0 TARGET Boost::headers)
