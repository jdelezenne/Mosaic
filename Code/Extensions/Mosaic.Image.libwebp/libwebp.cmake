mosaic_register_external_library("libwebp" "WebP Image Library")

include(FetchContent)
FetchContent_Declare(
	libwebp
	GIT_REPOSITORY https://chromium.googlesource.com/webm/libwebp
	GIT_TAG main
	GIT_SHALLOW TRUE
)

set(WEBP_BUILD_ANIM_UTILS OFF CACHE BOOL "" FORCE)
set(WEBP_BUILD_CWEBP OFF CACHE BOOL "" FORCE)
set(WEBP_BUILD_DWEBP OFF CACHE BOOL "" FORCE)
set(WEBP_BUILD_GIF2WEBP OFF CACHE BOOL "" FORCE)
set(WEBP_BUILD_IMG2WEBP OFF CACHE BOOL "" FORCE)
set(WEBP_BUILD_VWEBP OFF CACHE BOOL "" FORCE)
set(WEBP_BUILD_WEBPINFO OFF CACHE BOOL "" FORCE)
set(WEBP_BUILD_WEBPMUX OFF CACHE BOOL "" FORCE)
set(WEBP_BUILD_EXTRAS OFF CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(libwebp)

set_target_properties(
	webp
	webpdecoder
	webpdemux
	libwebpmux
	sharpyuv
	webpdecode
	webpdsp
	webpdspdecode
	webpencode
	webputils
	webputilsdecode
	PROPERTIES
		FOLDER "Externals/libwebp"
)
