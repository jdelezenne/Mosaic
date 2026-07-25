mosaic_register_external_library("curl" "URL transfer library (libcurl)")

set(BUILD_CURL_EXE OFF CACHE BOOL "" FORCE)
set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(CURL_ZLIB ON CACHE BOOL "" FORCE)
set(CURL_BROTLI OFF CACHE BOOL "" FORCE)
set(CURL_ZSTD OFF CACHE BOOL "" FORCE)
set(HTTP_ONLY ON CACHE BOOL "" FORCE)
set(CURL_DISABLE_INSTALL ON CACHE BOOL "" FORCE)
set(CURL_ENABLE_EXPORT_TARGET OFF CACHE BOOL "" FORCE)
set(BUILD_LIBCURL_DOCS OFF CACHE BOOL "" FORCE)
set(ENABLE_MANUAL OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
	curl
	GIT_REPOSITORY https://github.com/curl/curl.git
	GIT_TAG curl-8_7_1
)

FetchContent_MakeAvailable(curl)

# Upstream defines target 'libcurl'. Provide the common alias if missing
if(TARGET libcurl AND NOT TARGET CURL::libcurl)
	add_library(CURL::libcurl ALIAS libcurl)
endif()

if(TARGET curl_uninstall)
    set_target_properties(curl_uninstall PROPERTIES EXCLUDE_FROM_ALL TRUE)
endif()

set(curl_targets 
    libcurl_static
    libcurl_shared
    curl_uninstall
    man
    opts-man
)

foreach(_target ${curl_targets})
    if(TARGET ${_target})
        get_target_property(_target_type ${_target} TYPE)
        set_target_properties(${_target} PROPERTIES FOLDER "Externals/curl")
        suppress_external_warnings(${_target})
    endif()
endforeach()
