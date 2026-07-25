include(FetchContent)

mosaic_register_external_library("zlib" "General-purpose compression library")

FetchContent_Declare(
    zlib_external
    URL https://zlib.net/zlib132.zip
)

# zlib 1.3.x options (see upstream README-cmake.md)
set(ZLIB_BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(ZLIB_BUILD_SHARED OFF CACHE BOOL "" FORCE)
set(ZLIB_BUILD_STATIC ON CACHE BOOL "" FORCE)
set(ZLIB_INSTALL OFF CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(zlib_external)

if(TARGET zlibstatic AND NOT TARGET zlib::zlib)
    add_library(zlib::zlib ALIAS zlibstatic)
elseif(TARGET zlib AND NOT TARGET zlib::zlib)
    add_library(zlib::zlib ALIAS zlib)
endif()

foreach(_target zlib zlibstatic)
    if(TARGET ${_target})
        set_target_properties(${_target} PROPERTIES FOLDER "Externals/zlib")
        suppress_external_warnings(${_target})
    endif()
endforeach()
