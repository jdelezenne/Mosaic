# libspng

mosaic_register_external_library("libspng" "PNG image decoder")

add_library(
    libspng
    STATIC
    ${CMAKE_CURRENT_LIST_DIR}/spng/spng.c
)

target_compile_definitions(
    libspng
    PRIVATE
    SPNG_STATIC
)

target_include_directories(
    libspng
    PUBLIC
    ${CMAKE_CURRENT_LIST_DIR}
)

target_link_libraries(
    libspng
    PRIVATE
    zlib::zlib
)

set_target_properties(
    libspng
    PROPERTIES
        FOLDER
        "Externals"
)

suppress_external_warnings(libspng)
