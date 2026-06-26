mosaic_register_external_library("libdeflate" "High performance deflate/zlib compression")

FetchContent_Declare(
    libdeflate
    GIT_REPOSITORY https://github.com/ebiggers/libdeflate.git
    GIT_TAG v1.19
)

set(LIBDEFLATE_BUILD_STATIC_LIB ON CACHE BOOL "" FORCE)
set(LIBDEFLATE_BUILD_SHARED_LIB OFF CACHE BOOL "" FORCE)
set(LIBDEFLATE_BUILD_GZIP OFF CACHE BOOL "" FORCE)
set(LIBDEFLATE_BUILD_TESTS OFF CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(libdeflate)

if(TARGET libdeflate_prog_utils)
    set_target_properties(libdeflate_prog_utils PROPERTIES EXCLUDE_FROM_ALL TRUE)
endif()

if(TARGET libdeflate_shared)
    set_target_properties(libdeflate_shared PROPERTIES EXCLUDE_FROM_ALL TRUE)
endif()

if(TARGET libdeflate-gzip)
    set_target_properties(libdeflate-gzip PROPERTIES EXCLUDE_FROM_ALL TRUE)
endif()

if(NOT TARGET libdeflate_static)
    add_library(
        libdeflate_static
        STATIC
        ${libdeflate_SOURCE_DIR}/lib/adler32.c
        ${libdeflate_SOURCE_DIR}/lib/crc32.c
        ${libdeflate_SOURCE_DIR}/lib/deflate_compress.c
        ${libdeflate_SOURCE_DIR}/lib/deflate_decompress.c
        ${libdeflate_SOURCE_DIR}/lib/gzip_compress.c
        ${libdeflate_SOURCE_DIR}/lib/gzip_decompress.c
        ${libdeflate_SOURCE_DIR}/lib/utils.c
        ${libdeflate_SOURCE_DIR}/lib/zlib_compress.c
        ${libdeflate_SOURCE_DIR}/lib/zlib_decompress.c
    )

    target_include_directories(
        libdeflate_static
        PUBLIC
        ${libdeflate_SOURCE_DIR}
    )
endif()

set(_libdeflate_targets 
    libdeflate_static
    libdeflate_shared
    libdeflate_prog_utils
    libdeflate-gzip
)

foreach(_target ${_libdeflate_targets})
    if(TARGET ${_target})
        set_target_properties(${_target} PROPERTIES FOLDER "Externals/libdeflate")
        suppress_external_warnings(${_target})
    endif()
endforeach()
