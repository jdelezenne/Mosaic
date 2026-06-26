mosaic_register_external_library("STB" "Single-file public domain libraries")

FetchContent_Declare(
    stb
    GIT_REPOSITORY https://github.com/nothings/stb.git
    GIT_TAG master
)

FetchContent_MakeAvailable(stb)

add_library(
    stb
    STATIC
    ${stb_SOURCE_DIR}/stb_image.h
    ${stb_SOURCE_DIR}/stb_image_write.h
    ${CMAKE_CURRENT_BINARY_DIR}/stb.cpp
)

file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/stb.cpp
"#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image.h>
#include <stb_image_write.h>
")

target_include_directories(
    stb
    PUBLIC
    ${stb_SOURCE_DIR}
)

set_target_properties(
    stb
    PROPERTIES
        FOLDER "Externals/STB"
)

suppress_external_warnings(stb)
