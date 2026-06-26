include(FetchContent)

mosaic_register_external_library("zlib" "General-purpose compression library")

FetchContent_Declare(
    zlib_external
    URL https://zlib.net/zlib132.zip
)

set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(ZLIB_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(zlib_external)

if(TARGET zlibstatic)
    add_library(
        zlib::zlib
        ALIAS
        zlibstatic
    )
elseif(TARGET zlib)
    add_library(
        zlib::zlib
        ALIAS
        zlib
    )
endif()

set_target_properties(
    zlibstatic
    PROPERTIES
        FOLDER
        "Externals/zlib"
)

set_target_properties(
    zlib
    PROPERTIES
        FOLDER
        "Externals/zlib"
)

suppress_external_warnings(zlib)
suppress_external_warnings(zlibstatic)
