file(READ "${CMAKE_CURRENT_LIST_DIR}/pack.json" PACK_JSON)
string(JSON PACK_NAME GET "${PACK_JSON}" name)

if(NOT TARGET rigGenImageComponent)
	if(DEFINED RIGKIT_ROOT AND NOT RIGKIT_ROOT STREQUAL "")
		set(_dep_dir "${RIGKIT_ROOT}/packs/rigGenImageComponent")
	else()
		set(_dep_dir "${CMAKE_SOURCE_DIR}/packs/rigGenImageComponent")
	endif()
	if(EXISTS "${_dep_dir}/CMakeLists.txt")
		add_subdirectory("${_dep_dir}" "${CMAKE_BINARY_DIR}/packs/rigGenImageComponent")
	endif()
endif()

# Optional: HTTPS to Hugging Face. Pi: libcurl4-openssl-dev. MSYS: mingw-w64-*-curl.
# Without libcurl the pack still builds; the `hf` backend reports unavailable.
find_package(CURL QUIET)
if(NOT CURL_FOUND)
	find_package(PkgConfig QUIET)
	if(PkgConfig_FOUND)
		pkg_check_modules(PC_CURL libcurl)
		if(PC_CURL_FOUND)
			set(CURL_FOUND TRUE)
			set(CURL_INCLUDE_DIRS ${PC_CURL_INCLUDE_DIRS})
			set(CURL_LIBRARIES ${PC_CURL_LIBRARIES})
		endif()
	endif()
endif()

add_library(${PACK_NAME} STATIC
	src/rigGenImage.cpp
	src/rigGenImage.h
	src/GenImagePrefs.h
	src/GenImageRequest.h
	src/GenImageModels.h
	src/IGenImageBackend.h
	src/GenImageService.cpp
	src/GenImageService.h
	src/SGenImageTrigger.cpp
	src/SGenImageTrigger.h
	src/HfImageBackend.cpp
	src/HfImageBackend.h
)
target_link_libraries(${PACK_NAME} PUBLIC rigkit)
if(TARGET rigGenImageComponent)
	target_link_libraries(${PACK_NAME} PUBLIC rigGenImageComponent)
endif()
if(CURL_FOUND)
	target_sources(${PACK_NAME} PRIVATE src/HfImageClient.cpp src/HfImageClient.h)
	target_compile_definitions(${PACK_NAME} PRIVATE RIGGENIMAGE_HAS_CURL=1)
	if(TARGET CURL::libcurl)
		target_link_libraries(${PACK_NAME} PRIVATE CURL::libcurl)
	else()
		target_include_directories(${PACK_NAME} PRIVATE ${CURL_INCLUDE_DIRS})
		target_link_libraries(${PACK_NAME} PRIVATE ${CURL_LIBRARIES})
	endif()
	message(STATUS "Configured pack: ${PACK_NAME} (image-gen trunk + Hugging Face backend)")
else()
	message(STATUS
		"Configured pack: ${PACK_NAME} (image-gen trunk, no libcurl: Hugging Face backend unavailable)")
endif()
target_include_directories(${PACK_NAME} PUBLIC
	$<BUILD_INTERFACE:${CMAKE_CURRENT_LIST_DIR}/src>
)
target_compile_definitions(${PACK_NAME} PUBLIC RIGKIT_HAS_RIGGENIMAGE=1)
