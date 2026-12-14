file(READ "${CMAKE_CURRENT_LIST_DIR}/pack.json" PACK_JSON)
string(JSON PACK_NAME GET "${PACK_JSON}" name)

option(RIGPYTHON_EMBED "Link CPython Development.Embed when available" ON)

set(_rigPython_has_embed OFF)
if(RIGPYTHON_EMBED)
	find_package(Python3 COMPONENTS Interpreter Development.Embed QUIET)
	if(Python3_FOUND AND TARGET Python3::Python)
		set(_rigPython_has_embed ON)
	endif()
endif()

add_library(${PACK_NAME} STATIC
	src/rigPython.cpp
	src/rigPython.h
	src/PythonHost.h
	src/PythonRaster.cpp
	src/PythonRaster.h
)
target_link_libraries(${PACK_NAME} PUBLIC rigkit)
target_include_directories(${PACK_NAME} PUBLIC
	$<BUILD_INTERFACE:${CMAKE_CURRENT_LIST_DIR}/src>
)
target_compile_definitions(${PACK_NAME} PUBLIC RIGKIT_HAS_RIGPYTHON=1)
if(_rigPython_has_embed)
	target_compile_definitions(${PACK_NAME} PUBLIC RIGPYTHON_HAS_EMBED=1)
	target_link_libraries(${PACK_NAME} PUBLIC Python3::Python)
	if(WIN32)
		# Apps need python3xx.dll next to the exe, plus a ._pth so the isolated
		# embed finds the install stdlib. add_rigkit_application deploys
		# RIGKIT_RUNTIME_FILES via POST_BUILD. Resolve the DLL here - the
		# Python3::Python imported target is not visible at app scope.
		get_target_property(_rigPython_dll Python3::Python IMPORTED_LOCATION_RELEASE)
		if(NOT _rigPython_dll)
			get_target_property(_rigPython_dll Python3::Python IMPORTED_LOCATION)
		endif()
		if(_rigPython_dll AND _rigPython_dll MATCHES "\\.dll$")
			set(_rigPython_pth
				"${CMAKE_CURRENT_BINARY_DIR}/python${Python3_VERSION_MAJOR}${Python3_VERSION_MINOR}._pth")
			get_filename_component(_rigPython_prefix "${Python3_STDLIB}" DIRECTORY)
			file(WRITE "${_rigPython_pth}" "${Python3_STDLIB}\n${_rigPython_prefix}/DLLs\n")
			set_target_properties(${PACK_NAME} PROPERTIES
				RIGKIT_RUNTIME_FILES "${_rigPython_dll};${_rigPython_pth}")
		endif()
	endif()
	message(STATUS "Configured pack: ${PACK_NAME} (CPython embed ${Python3_VERSION})")
else()
	message(STATUS "Configured pack: ${PACK_NAME} (no CPython embed - available()=false)")
endif()
