find_package(Python3 COMPONENTS Development REQUIRED)

target_link_libraries(
    ${MOSAIC_CURRENT_MODULE_TARGET}
    PRIVATE
    Python3::Python
)

# Copy content folder (Python scripts) to extension output dir
set(extension_binary_dir "${MOSAIC_BINARIES_DIRECTORY}/Extensions/Mosaic.Tool.Python")
set(content_src_dir "${MOSAIC_CURRENT_MODULE_DIR}/../content")
if(EXISTS "${content_src_dir}")
    add_custom_command(
        TARGET ${MOSAIC_CURRENT_MODULE_TARGET} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "${extension_binary_dir}/content"
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${content_src_dir}" "${extension_binary_dir}/content"
        COMMENT "Copying Python content scripts to extension output"
        VERBATIM
    )
endif()
