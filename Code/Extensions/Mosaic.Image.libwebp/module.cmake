include("${CMAKE_CURRENT_LIST_DIR}/libwebp.cmake")

target_link_libraries(
	${MOSAIC_CURRENT_MODULE_TARGET}
	PRIVATE
	webp
	webpdemux
	libwebpmux
)
