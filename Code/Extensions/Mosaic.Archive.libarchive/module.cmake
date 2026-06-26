include(${CMAKE_CURRENT_LIST_DIR}/libarchive.cmake)

target_link_libraries(
    ${MOSAIC_CURRENT_MODULE_TARGET}
    PRIVATE
    archive_static
)
