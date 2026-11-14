#[[
	Helper for custom find modules that expose Emscripten ports as imported targets.

	af_emscripten_port(<package>
		PORT <port-name>
		[MAJOR <major>]           # accepted major version of the package, default 3
		[VERSION <version>]       # informational only, stored in <package>_VERSION
		[TARGET <target>]         # name of the created target, default <package>::<package>
		[OPTIONS <option>...])    # port options, joined as --use-port=<port>:opt1:opt2

	Creates the INTERFACE IMPORTED target (<package>::<package> by default) that
	adds --use-port=... to both compile and link options.

	Sets in the caller's scope:
		<package>_FOUND
		<package>_VERSION
]]
include_guard(GLOBAL)
include(FindPackageMessage)

function(af_emscripten_port package)
  cmake_parse_arguments(PARSE_ARGV 1 ARG "" "PORT;MAJOR;VERSION;TARGET" "OPTIONS")

  if(NOT ARG_PORT)
    message(FATAL_ERROR "af_emscripten_port(${package}): PORT is required.")
  endif()
  if(NOT ARG_MAJOR)
    set(ARG_MAJOR 3)
  endif()
  if(NOT ARG_VERSION)
    set(ARG_VERSION "unknown")
  endif()

  # Reject requests for an incompatible major version
  if(DEFINED ${package}_FIND_VERSION_MAJOR AND NOT ${package}_FIND_VERSION_MAJOR EQUAL ARG_MAJOR)
    message(FATAL_ERROR
      "The requested ${package} version ${${package}_FIND_VERSION} is invalid "
      "(Emscripten port provides major version ${ARG_MAJOR}).")
  endif()

  if(ARG_TARGET)
    set(target "${ARG_TARGET}")
  else()
    set(target "${package}::${package}")
  endif()

  if(NOT TARGET ${target})
    set(flag "--use-port=${ARG_PORT}")
    if(ARG_OPTIONS)
      list(JOIN ARG_OPTIONS ":" port_options)
      string(APPEND flag ":${port_options}")
    endif()

    add_library(${target} INTERFACE IMPORTED GLOBAL)
    target_compile_options(${target} INTERFACE "${flag}")
    target_link_options(${target} INTERFACE "${flag}")

    find_package_message(
      "${package}"
      "${package} is provided by the Emscripten SDK port '${ARG_PORT}'."
      "[${flag}]"
    )
  endif()

  set(${package}_FOUND TRUE PARENT_SCOPE)
  set(${package}_VERSION "${ARG_VERSION}" PARENT_SCOPE)
endfunction()
