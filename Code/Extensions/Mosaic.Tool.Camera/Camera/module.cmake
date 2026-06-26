if(APPLE)
    target_link_libraries(
        ${MOSAIC_CURRENT_MODULE_TARGET}
        PRIVATE
        "-framework AppKit"
        "-framework AVFoundation"
        "-framework CoreMedia"
        "-framework CoreVideo"
        "-framework Foundation"
    )

    set_source_files_properties(
        ${MOSAIC_CURRENT_MODULE_DIR}/Sources/Platform/macOS/CameraService.mm
        PROPERTIES
        COMPILE_FLAGS "-fobjc-arc"
    )
endif()
