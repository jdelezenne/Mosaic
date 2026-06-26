if(WIN32)
    target_compile_definitions(
        ${MOSAIC_CURRENT_MODULE_TARGET}
        PRIVATE
            _WIN32_DCOM
            UNICODE
    )

    target_link_libraries(
        ${MOSAIC_CURRENT_MODULE_TARGET}
        PRIVATE
            ole32
            oleaut32
            uuid
    )
endif()
