set(SOURCES
    Sources/Mosaic/Shell/Main.cpp
    Sources/Mosaic/Shell/Application.cpp
    Sources/Mosaic/Shell/Application.hpp
    Sources/Mosaic/Shell/MainWindow.cpp
    Sources/Mosaic/Shell/MainWindow.hpp
)

add_executable(
    MosaicShell
)

# Add test files only for DEBUG builds
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    list(APPEND SOURCES
        Sources/Mosaic/Shell/Tests/TestManager.cpp
        Sources/Mosaic/Shell/Tests/TestManager.hpp
        Sources/Mosaic/Shell/Tests/TestModule.cpp
        Sources/Mosaic/Shell/Tests/TestModule.hpp
    )

    target_compile_definitions(
        MosaicShell 
        PRIVATE
        MOSAIC_DEBUG_TESTS
    )
endif()

target_sources(
    MosaicShell
    PRIVATE
    ${SOURCES}
)

mosaic_setup_target(
    MosaicShell
)

if(WIN32)
    set_target_properties(
        MosaicShell
        PROPERTIES
            WIN32_EXECUTABLE TRUE
    )

    set_property(MOSAIC_WIN32_PATH "${CMAKE_SOURCE_DIR}/Code/Platform/Windows")

    target_sources(
        MosaicShell
        PRIVATE
        "${MOSAIC_WIN32_PATH}/App.rc"
    )

    target_include_directories(
        MosaicShell
        PRIVATE
        ${MOSAIC_WIN32_PATH}
    )
endif()

target_include_directories(
    MosaicShell
    PRIVATE
    Sources
)

target_link_libraries(
    MosaicShell
    PRIVATE
    MosaicWorkspace
)

set_target_properties(
    MosaicShell
    PROPERTIES
    OUTPUT_NAME "MosaicShell"
    FOLDER "Mosaic/App"
)

mosaic_configure_build_info(MosaicShell)
mosaic_configure_external_libraries(MosaicShell)
mosaic_setup_target_extensions_auto(MosaicShell)

set(content_dir "${CMAKE_SOURCE_DIR}/Code/MosaicWorkspace/Content")
if(EXISTS ${content_dir})
    add_custom_command(
        TARGET MosaicShell POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${content_dir} "$<TARGET_FILE_DIR:MosaicShell>/Content"
        VERBATIM
    )
endif()
