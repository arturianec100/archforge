#[[
	af_add_executable(<target> <sources>...)

	Creates an executable linked with af_common_options (C++ standard, warnings,
	sanitizers) and af_no_exceptions. For Emscripten it additionally produces an
	.html output and applies the link flags that only make sense for final executables.

	Must be called after Targets.cmake has been processed.
]]
function(af_add_executable target)
  add_executable(${target} ${ARGN})
  target_link_libraries(${target} PRIVATE af_common_options af_no_exceptions)

  if(EMSCRIPTEN)
    set_target_properties(${target} PROPERTIES SUFFIX ".html")
    target_link_options(${target} PRIVATE
      -sALLOW_MEMORY_GROWTH=1
      -sMAXIMUM_MEMORY=4gb
    )
  endif()
endfunction()

#[[
	arf_check_group(<name>)

	Registers a check group and creates the option ARF_CHECK_<name> (ON by
	default). The group is appended to the global ARF_CHECK_GROUPS list, which
	the engine CMakeLists turns into ARF_CHECK_<name> compile definitions.
]]
function(arf_check_group name)
  option(ARF_CHECK_${name} "Enable check group ${name}" ON)
  set_property(GLOBAL APPEND PROPERTY ARF_CHECK_GROUPS ${name})
endfunction()

# Results of math operations (hot path), and math factories/inputs.
arf_check_group(MATH_HOT)
arf_check_group(MATH_REST)
