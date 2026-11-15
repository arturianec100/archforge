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
