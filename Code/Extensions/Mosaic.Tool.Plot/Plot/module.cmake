include(${CMAKE_CURRENT_LIST_DIR}/../ExprTk.cmake)

target_link_libraries(
    ${MOSAIC_CURRENT_MODULE_TARGET}
    PRIVATE
    exprtk
)


