include("${CMAKE_CURRENT_LIST_DIR}/External/libspng/libspng.cmake")

target_link_libraries(
    ${MOSAIC_CURRENT_MODULE_TARGET}
    PRIVATE
    libspng
)
