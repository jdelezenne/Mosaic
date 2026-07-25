FetchContent_Declare(
    freetype
    GIT_REPOSITORY https://github.com/freetype/freetype.git
    GIT_TAG master
)

set(FT_DISABLE_HARFBUZZ ON CACHE BOOL "" FORCE)
set(FT_DISABLE_BROTLI ON CACHE BOOL "" FORCE)
set(FT_DISABLE_BZIP2 ON CACHE BOOL "" FORCE)

set(SKIP_INSTALL_ALL ON CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(freetype)

set_target_properties(
    freetype
    PROPERTIES
    FOLDER "Externals/freetype"
)

mosaic_register_external_library("FreeType" "Font rendering library")

suppress_external_warnings(freetype)
