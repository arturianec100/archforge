#[[
	af_add_executable(<target> <sources>...)

	Creates an executable linked with af_common_options (C++ standard, warnings,
	sanitizers). For Emscripten it additionally produces an .html output and
	applies the link flags that only make sense for final executables.

	Must be called after Targets.cmake has been processed.
]]
function(af_add_executable target)
  add_executable(${target} ${ARGN})
  target_link_libraries(${target} PRIVATE af_common_options)

  if(EMSCRIPTEN)
    set_target_properties(${target} PROPERTIES SUFFIX ".html")
    target_link_options(${target} PRIVATE
      -sALLOW_MEMORY_GROWTH=1
      -sMAXIMUM_MEMORY=4gb
    )
  endif()
endfunction()

#[[
	af_engine_module([SOURCES <source>...])

	Called from engine/<module>/CMakeLists.txt. Adds the module to archforge_engine:
		- <module>/include       becomes a PUBLIC include directory
		- SOURCES                are compiled into archforge_engine
		- <module>/tests         is added with add_subdirectory() when it has a CMakeLists.txt

	The module name is the name of the directory that contains the calling CMakeLists.txt.

	Example engine/vfs/CMakeLists.txt:
		af_engine_module(SOURCES
		  src/path.cpp
		  src/mount_table.cpp
		)
]]
function(af_engine_module)
  cmake_parse_arguments(PARSE_ARGV 0 ARG "" "" "SOURCES")
  if(ARG_UNPARSED_ARGUMENTS)
    message(FATAL_ERROR "af_engine_module: unknown arguments: ${ARG_UNPARSED_ARGUMENTS}")
  endif()

  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/include")
    target_include_directories(archforge_engine PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
  endif()

  if(ARG_SOURCES)
    target_sources(archforge_engine PRIVATE ${ARG_SOURCES})
  endif()

  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/CMakeLists.txt")
    add_subdirectory(tests)
  endif()
endfunction()

#[[
	af_add_test(<name>
		SOURCES <source>...
		[LIBRARIES <target>...]     # extra libraries, archforge::engine is always linked
		[ARGS <arg>...]             # command line arguments passed to the test
		[LABELS <label>...])        # ctest labels, run a subset with: ctest -L <label>

	Creates the executable archforge_test_<name> (characters other than [A-Za-z0-9_]
	replaced with '_') linked with af_test_options and registers it with ctest
	as <name>. A test passes when main() returns 0.

	Emscripten: the test is built as .js and run by CMAKE_CROSSCOMPILING_EMULATOR
	(node). ctest adds the emulator automatically.
]]
function(af_add_test name)
  cmake_parse_arguments(PARSE_ARGV 1 ARG "" "" "SOURCES;LIBRARIES;ARGS;LABELS")
  if(ARG_UNPARSED_ARGUMENTS)
    message(FATAL_ERROR "af_add_test(${name}): unknown arguments: ${ARG_UNPARSED_ARGUMENTS}")
  endif()
  if(NOT ARG_SOURCES)
    message(FATAL_ERROR "af_add_test(${name}): SOURCES is required.")
  endif()

  string(MAKE_C_IDENTIFIER "archforge_test_${name}" target)
  add_executable(${target} ${ARG_SOURCES})
  target_link_libraries(${target} PRIVATE af_test_options ${ARG_LIBRARIES})

  if(EMSCRIPTEN)
    set_target_properties(${target} PROPERTIES SUFFIX ".js")
    target_link_options(${target} PRIVATE
      -sALLOW_MEMORY_GROWTH=1
      -sEXIT_RUNTIME=1 # exit code of main() becomes the exit code of node
      -sENVIRONMENT=node
    )
  endif()

  add_test(NAME ${name} COMMAND ${target} ${ARG_ARGS})
  if(ARG_LABELS)
    set_tests_properties(${name} PROPERTIES LABELS "${ARG_LABELS}")
  endif()
endfunction()

#[[
	af_add_module_tests([MODULE <module>]
		SOURCES <source>...
		[LIBRARIES <target>...])

	Called from engine/<module>/tests/CMakeLists.txt. Creates one test per source
	file with af_add_test(). Test name is <module>.<source file name without extension>,
	all tests get the label <module>.

	MODULE defaults to the name of the parent directory of the calling
	CMakeLists.txt (engine/<module>/tests -> <module>).

	Example engine/vfs/tests/CMakeLists.txt:
		af_add_module_tests(SOURCES
		  path_test.cpp
		  mount_table_test.cpp
		)
	Run only these tests: ctest -L vfs
]]
function(af_add_module_tests)
  cmake_parse_arguments(PARSE_ARGV 0 ARG "" "MODULE" "SOURCES;LIBRARIES")
  if(ARG_UNPARSED_ARGUMENTS)
    message(FATAL_ERROR "af_add_module_tests: unknown arguments: ${ARG_UNPARSED_ARGUMENTS}")
  endif()
  if(NOT ARG_SOURCES)
    message(FATAL_ERROR "af_add_module_tests: SOURCES is required.")
  endif()

  if(NOT ARG_MODULE)
    get_filename_component(module_dir "${CMAKE_CURRENT_SOURCE_DIR}" DIRECTORY)
    get_filename_component(ARG_MODULE "${module_dir}" NAME)
  endif()

  foreach(source IN LISTS ARG_SOURCES)
    get_filename_component(source_name "${source}" NAME_WE)
    af_add_test("${ARG_MODULE}.${source_name}"
      SOURCES "${source}"
      LIBRARIES ${ARG_LIBRARIES}
      LABELS "${ARG_MODULE}"
    )
  endforeach()
endfunction()
