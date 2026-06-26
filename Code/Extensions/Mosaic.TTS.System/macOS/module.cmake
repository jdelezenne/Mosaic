if(APPLE)
    target_link_libraries(
        ${MOSAIC_CURRENT_MODULE_TARGET}
        PRIVATE
        "-framework AppKit"
        "-framework AVFoundation"
        "-framework AudioToolbox"
        "-framework Foundation"
    )

    set_source_files_properties(
        ${MOSAIC_CURRENT_MODULE_DIR}/Sources/MacTtsProvider.mm
        PROPERTIES
        COMPILE_FLAGS "-fobjc-arc"
    )
endif()
