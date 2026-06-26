mosaic_register_external_library("giflib" "GIF Image Library")

include(FetchContent)
FetchContent_Declare(
	giflib
	GIT_REPOSITORY https://git.code.sf.net/p/giflib/code
	GIT_TAG master
	GIT_SHALLOW TRUE
)

FetchContent_MakeAvailable(giflib)

add_library(
	giflib
	STATIC
	${giflib_SOURCE_DIR}/dgif_lib.c
	${giflib_SOURCE_DIR}/egif_lib.c
	${giflib_SOURCE_DIR}/gif_err.c
	${giflib_SOURCE_DIR}/gif_font.c
	${giflib_SOURCE_DIR}/gif_hash.c
	${giflib_SOURCE_DIR}/gifalloc.c
	${giflib_SOURCE_DIR}/openbsd-reallocarray.c
	${giflib_SOURCE_DIR}/quantize.c
)

target_include_directories(
	giflib
	PUBLIC
	${giflib_SOURCE_DIR}
)

set_target_properties(
	giflib
	PROPERTIES
		FOLDER "Externals/giflib"
)
