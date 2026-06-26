if(APPLE)
    # macOS requires the util library for openpty() function
    target_link_libraries(${MOSAIC_CURRENT_MODULE_TARGET} PRIVATE
        "-lutil"  
    )
endif()
