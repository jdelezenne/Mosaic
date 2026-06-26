add_executable(
    MosaicServer
    Sources/Mosaic/Main.cpp
)

mosaic_setup_target(MosaicServer)

target_link_libraries(
    MosaicServer
    PRIVATE
    MosaicServerCore
)

set_target_properties(
    MosaicServer
    PROPERTIES
    OUTPUT_NAME "MosaicServer"
    FOLDER "Mosaic/Server"
)

set(config_file "${CMAKE_CURRENT_SOURCE_DIR}/config.json")

if(EXISTS "${config_file}")
    add_custom_command(
        TARGET MosaicServer POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy "${config_file}" "$<TARGET_FILE_DIR:MosaicServer>/config.json"
        VERBATIM
    )
endif()

# Copy entire Content directory next to the server binary
set(content_dir "${CMAKE_CURRENT_SOURCE_DIR}/Content")
if(EXISTS "${content_dir}")
    add_custom_command(
        TARGET MosaicServer POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:MosaicServer>/Content"
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${content_dir}" "$<TARGET_FILE_DIR:MosaicServer>/Content"
        VERBATIM
    )
endif()
