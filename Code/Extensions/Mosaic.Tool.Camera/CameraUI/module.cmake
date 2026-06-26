if(APPLE)
    set_source_files_properties(
        ${MOSAIC_CURRENT_MODULE_DIR}/Sources/Platform/macOS/ImageWrite.mm
        PROPERTIES
        COMPILE_FLAGS "-fobjc-arc"
    )
endif()


