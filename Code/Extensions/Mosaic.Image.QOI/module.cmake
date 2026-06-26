include("${CMAKE_CURRENT_LIST_DIR}/qoi.cmake")

target_link_libraries(
	${MOSAIC_CURRENT_MODULE_TARGET}
	PRIVATE
	qoi
)

