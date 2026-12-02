# Compile-fail tests: each .cpp must fail to compile with the diagnostics its "// Expected: <regex>" lines describe,
# see run_compile_fail.cmake. A source that compiles fails the test too.
# "compile_fail/missing_save.cpp" -> test and target "test_compile_fail_missing_save"

file(GLOB sources CONFIGURE_DEPENDS *.cpp)
foreach (source IN LISTS sources)
	cmake_path(GET source STEM stem)
	set(name test_compile_fail_${stem})

	# The target only carries the compile command; the test runs it, a nested build of the tree could not run in parallel
	add_library(${name} OBJECT EXCLUDE_FROM_ALL ${source})
	target_link_libraries(${name} PRIVATE vide::vide)
	set_target_properties(${name} PROPERTIES EXPORT_COMPILE_COMMANDS ON)

	add_test(NAME ${name} COMMAND ${CMAKE_COMMAND}
			-DSOURCE=${source}
			-DCOMPILE_COMMANDS=${CMAKE_BINARY_DIR}/compile_commands.json
			-P ${CMAKE_CURRENT_SOURCE_DIR}/run_compile_fail.cmake)
endforeach ()
