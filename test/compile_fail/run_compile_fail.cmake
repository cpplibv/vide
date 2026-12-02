# Compiles one compile-fail source with the command of its target, then checks the compiler output against the
# expectation lines of the source:
#   // Expected: <regex>        matched with the ANSI color escapes removed, so passes with colors on or off
#   // Expected raw: <regex>    matched against the output as is, escapes included
# Every line must match, the compile must fail, and with a single error: follow-up errors bury the message
# The compiler output is echoed as it runs, pass or fail; "ctest -V" shows it for passing tests too
# Usage: cmake -DSOURCE=<file.cpp> -DCOMPILE_COMMANDS=<compile_commands.json> -P run_compile_fail.cmake

# The compiler itself, not a build of the target: tests may run in parallel, nested builds of one tree may not
if (NOT EXISTS ${COMPILE_COMMANDS})
	message(FATAL_ERROR "Compile-fail test of ${SOURCE}: no ${COMPILE_COMMANDS}, the generator must be Ninja or Makefiles")
endif ()
file(READ ${COMPILE_COMMANDS} commands)
string(JSON command_count LENGTH "${commands}")
set(command "")
if (command_count GREATER 0)
	math(EXPR last_index "${command_count} - 1")
	foreach (index RANGE ${last_index})
		string(JSON entry GET "${commands}" ${index})
		string(JSON file GET "${entry}" file)
		cmake_path(COMPARE "${file}" EQUAL "${SOURCE}" same_file)
		if (same_file)
			string(JSON directory GET "${entry}" directory)
			string(JSON command GET "${entry}" command)
			string(JSON object GET "${entry}" output)
			break ()
		endif ()
	endforeach ()
endif ()
if (command STREQUAL "")
	message(FATAL_ERROR "Compile-fail test of ${SOURCE}: no compile command in ${COMPILE_COMMANDS}, reconfigure the build tree")
endif ()

separate_arguments(command NATIVE_COMMAND "${command}")
# The build system creates the object directory, the compiler does not
cmake_path(ABSOLUTE_PATH object BASE_DIRECTORY ${directory})
cmake_path(GET object PARENT_PATH object_directory)
file(MAKE_DIRECTORY ${object_directory})

execute_process(
		COMMAND ${command}
		WORKING_DIRECTORY ${directory}
		OUTPUT_VARIABLE raw_output
		ERROR_VARIABLE raw_output
		ECHO_OUTPUT_VARIABLE
		ECHO_ERROR_VARIABLE
		RESULT_VARIABLE compile_result)

string(ASCII 27 escape)
# "\033[01;31m\033[K" -> "": the compiler's own coloring (-fdiagnostics-color) as well as VIDE_DIAGNOSTIC_COLORS
string(REGEX REPLACE "${escape}\\[[0-9;]*[A-Za-z]" "" output "${raw_output}")

set(failures "")
if (compile_result EQUAL 0)
	string(APPEND failures "\n  the compile succeeded")
endif ()

string(REGEX MATCHALL "error:" errors "${output}")
list(LENGTH errors error_count)
if (error_count GREATER 1)
	string(APPEND failures "\n  ${error_count} errors instead of one")
endif ()

# Parsed by hand, not through file(STRINGS): CMake lists would split or join regexes on ';' and unbalanced '['
file(READ ${SOURCE} source)
string(PREPEND source "\n")
set(expected_count 0)
while (TRUE)
	string(FIND "${source}" "\n// Expected" line_start)
	if (line_start EQUAL -1)
		break ()
	endif ()
	math(EXPR line_start "${line_start} + 1")
	string(SUBSTRING "${source}" ${line_start} -1 source)
	string(FIND "${source}" "\n" line_end)
	if (line_end EQUAL -1)
		set(line "${source}")
		set(source "")
	else ()
		string(SUBSTRING "${source}" 0 ${line_end} line)
		string(SUBSTRING "${source}" ${line_end} -1 source)
	endif ()
	string(REGEX REPLACE "\r$" "" line "${line}")

	if (line MATCHES "^// Expected: (.*)$")
		set(regex "${CMAKE_MATCH_1}")
		set(subject "${output}")
	elseif (line MATCHES "^// Expected raw: (.*)$")
		set(regex "${CMAKE_MATCH_1}")
		set(subject "${raw_output}")
	else ()
		string(APPEND failures "\n  unknown expectation line: ${line}")
		continue ()
	endif ()

	math(EXPR expected_count "${expected_count} + 1")
	string(REGEX MATCH "${regex}" match "${subject}")
	if (match STREQUAL "")
		string(APPEND failures "\n  no match for: ${line}")
	endif ()
endwhile ()

if (expected_count EQUAL 0)
	string(APPEND failures "\n  ${SOURCE} has no \"// Expected: <regex>\" line")
endif ()

if (NOT failures STREQUAL "")
	message(FATAL_ERROR "Compile-fail test of ${SOURCE} failed:${failures}")
endif ()
