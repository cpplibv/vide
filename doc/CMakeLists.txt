find_package(Doxygen)
if (NOT DOXYGEN_FOUND)
	return()
endif ()

configure_file(doxygen.in doxygen.cfg @ONLY)
add_custom_target(doc
		COMMAND Doxygen::doxygen ${CMAKE_CURRENT_BINARY_DIR}/doxygen.cfg
		WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
		COMMENT "Generating API documentation with Doxygen into ${CMAKE_CURRENT_BINARY_DIR}/html"
		VERBATIM)
