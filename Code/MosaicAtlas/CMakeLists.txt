set(SOURCES
    Sources/Mosaic/Atlas/Main.cpp
    Sources/Mosaic/Atlas/Application.cpp
    Sources/Mosaic/Atlas/Application.hpp
    Sources/Mosaic/Atlas/MainWindow.cpp
    Sources/Mosaic/Atlas/MainWindow.hpp
)

add_executable(
    MosaicAtlas
)

# Add test files only for DEBUG builds
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    list(APPEND SOURCES
        Sources/Mosaic/Atlas/Tests/TestManager.cpp
        Sources/Mosaic/Atlas/Tests/TestManager.hpp
        Sources/Mosaic/Atlas/Tests/TestModule.cpp
        Sources/Mosaic/Atlas/Tests/TestModule.hpp
    )

    target_compile_definitions(
        MosaicAtlas
        PRIVATE
        MOSAIC_DEBUG_TESTS
    )
endif()

target_sources(
    MosaicAtlas
    PRIVATE
    ${SOURCES}
)

mosaic_setup_target(
    MosaicAtlas
)

if(WIN32)
    set_target_properties(
        MosaicAtlas
        PROPERTIES
            WIN32_EXECUTABLE TRUE
    )

    set_property(MOSAIC_WIN32_PATH "${CMAKE_SOURCE_DIR}/Code/Platform/Windows")

    target_sources(
        MosaicAtlas
        PRIVATE
        "${MOSAIC_WIN32_PATH}/App.rc"
    )

    target_include_directories(
        MosaicAtlas
        PRIVATE
        ${MOSAIC_WIN32_PATH}
    )
endif()

target_include_directories(
    MosaicAtlas
    PRIVATE
    Sources
)

target_link_libraries(
    MosaicAtlas
    PRIVATE
    MosaicWorkspace
)

set_target_properties(
    MosaicAtlas
    PROPERTIES
    OUTPUT_NAME "MosaicAtlas"
    FOLDER "Mosaic/App"
)

mosaic_configure_build_info(MosaicAtlas)
mosaic_configure_external_libraries(MosaicAtlas)
mosaic_setup_target_extensions_auto(MosaicAtlas)

set(content_dir "${CMAKE_SOURCE_DIR}/Code/MosaicWorkspace/Content")
if(EXISTS ${content_dir})
    add_custom_command(
        TARGET MosaicAtlas POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${content_dir} "$<TARGET_FILE_DIR:MosaicAtlas>/Content"
        VERBATIM
    )
endif()
