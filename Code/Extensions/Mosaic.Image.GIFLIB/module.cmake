include("${CMAKE_CURRENT_LIST_DIR}/giflib.cmake")

target_link_libraries(
	${MOSAIC_CURRENT_MODULE_TARGET}
	PRIVATE
	giflib
)
