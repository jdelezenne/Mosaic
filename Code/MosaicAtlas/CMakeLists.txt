set(SOURCES
    Sources/Mosaic/Main.cpp
    Sources/Mosaic/Application.cpp
    Sources/Mosaic/Application.hpp
    Sources/Mosaic/NavigationService.cpp
    Sources/Mosaic/NavigationService.hpp
    #Sources/Mosaic/BuiltinProviders.cpp
    #Sources/Mosaic/BuiltinProviders.hpp
    Sources/Mosaic/UI/ImageCache.cpp
    Sources/Mosaic/UI/ImageCache.hpp
    Sources/Mosaic/UI/AboutDialog.cpp
    Sources/Mosaic/UI/AboutDialog.hpp
    Sources/Mosaic/UI/QuitConfirmationDialog.cpp
    Sources/Mosaic/UI/QuitConfirmationDialog.hpp
    Sources/Mosaic/UI/MainWindow.cpp
    Sources/Mosaic/UI/MainWindow.hpp
    Sources/Mosaic/UI/SplashWindow.cpp
    Sources/Mosaic/UI/SplashWindow.hpp

    Sources/Mosaic/UI/SettingOrder.cpp
    Sources/Mosaic/UI/SettingOrder.hpp

    Sources/Mosaic/UI/WindowService.cpp
    Sources/Mosaic/UI/WindowService.hpp

    #Sources/Mosaic/UI/Views/ImageView.cpp
    #Sources/Mosaic/UI/Views/ImageView.hpp
    #Sources/Mosaic/UI/Views/AudioView.cpp
    #Sources/Mosaic/UI/Views/AudioView.hpp
    #Sources/Mosaic/UI/Views/MusicView.cpp
    #Sources/Mosaic/UI/Views/MusicView.hpp
    #Sources/Mosaic/UI/Views/TextView.cpp
    #Sources/Mosaic/UI/Views/TextView.hpp
    #Sources/Mosaic/UI/Views/HexView.cpp
    #Sources/Mosaic/UI/Views/HexView.hpp
    #Sources/Mosaic/UI/Views/DetailsView.cpp
    #Sources/Mosaic/UI/Views/DetailsView.hpp
    #Sources/Mosaic/UI/Views/FilesView.cpp
    #Sources/Mosaic/UI/Views/FilesView.hpp
    #Sources/Mosaic/UI/Views/NavigationView.cpp
    #Sources/Mosaic/UI/Views/NavigationView.hpp
    #Sources/Mosaic/UI/Views/GameView.cpp
    #Sources/Mosaic/UI/Views/GameView.hpp
    #Sources/Mosaic/UI/Views/PaletteView.cpp
    #Sources/Mosaic/UI/Views/PaletteView.hpp
    #Sources/Mosaic/UI/Views/GameContentView.cpp
    #Sources/Mosaic/UI/Views/GameContentView.hpp
    #Sources/Mosaic/UI/Views/MapView.cpp
    #Sources/Mosaic/UI/Views/MapView.hpp
)

add_executable(
    MosaicDesktop
)



target_sources(
    MosaicDesktop
    PRIVATE
    ${SOURCES}
)

mosaic_setup_target(
    MosaicDesktop
    GROUP_NAME "Mosaic"
)

if(WIN32)
    set_target_properties(
        MosaicDesktop
        PROPERTIES
            WIN32_EXECUTABLE TRUE
    )

    set_property(MOSAIC_WIN32_PATH "${CMAKE_SOURCE_DIR}/Code/Platform/Windows")

    target_sources(
        MosaicDesktop
        PRIVATE
        "${MOSAIC_WIN32_PATH}/App.rc"
    )

    target_include_directories(
        MosaicDesktop
        PRIVATE
        ${MOSAIC_WIN32_PATH}
    )
endif()

target_include_directories(
    MosaicDesktop
    PRIVATE
    Sources
)

target_link_libraries(
    MosaicDesktop
    PRIVATE
    MosaicUI
)

set_target_properties(
    MosaicDesktop
    PROPERTIES
    OUTPUT_NAME "Mosaic"
    FOLDER "Mosaic/App"
)

set_property(
    DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    PROPERTY VS_STARTUP_PROJECT MosaicDesktop
)

mosaic_configure_build_info(MosaicDesktop)
mosaic_configure_external_libraries(MosaicDesktop)

# Configure extensions for this target (build dependencies and copy logic)
mosaic_setup_target_extensions_auto(MosaicDesktop)

set(content_dir "${CMAKE_CURRENT_SOURCE_DIR}/Content")
if(EXISTS ${content_dir})
    add_custom_command(
        TARGET MosaicDesktop POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${content_dir} "$<TARGET_FILE_DIR:MosaicDesktop>/Content"
        VERBATIM
    )
endif()

if(APPLE)
    target_compile_definitions(
        MosaicCore
        PUBLIC
        MOSAIC_MACOS_BUNDLE
    )
    
    target_compile_definitions(
        MosaicUI
        PUBLIC
        MOSAIC_MACOS_BUNDLE
    )
endif()

if(APPLE)
    set(app_macos_icon_file "App.icns")
    set(app_macos_icon_file_path "${CMAKE_SOURCE_DIR}/Code/Platform/Mac/${app_macos_icon_file}")
    set(app_macos_info_plist "${CMAKE_SOURCE_DIR}/Code/Platform/Mac/Info.plist")

    add_executable(
        MosaicAppBundle
        ${SOURCES}
    )

    mosaic_setup_target(MosaicAppBundle)

    target_include_directories(
        MosaicAppBundle
        PRIVATE
        "Sources"
    )

    set_target_properties(
        MosaicAppBundle
        PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY "${MOSAIC_BINARIES_DIRECTORY}"
            OUTPUT_NAME "Mosaic"
            FOLDER "Mosaic/App"
    )

    # Make bundle depend on regular app to ensure extension modules are built first
    add_dependencies(MosaicAppBundle MosaicDesktop)

    set_source_files_properties(
        ${app_macos_icon_file_path}
        PROPERTIES
        MACOSX_PACKAGE_LOCATION "Resources"
    )

    target_sources(
        MosaicAppBundle
        PRIVATE
        ${app_macos_icon_file_path}
    )

    set_target_properties(
        MosaicAppBundle
        PROPERTIES
            MACOSX_BUNDLE TRUE
            OUTPUT_NAME "Mosaic"
            FOLDER "Mosaic/App"
    )

    set_target_properties(
        MosaicAppBundle
        PROPERTIES
            MACOSX_BUNDLE_ICON_FILE ${app_macos_icon_file}
            MACOSX_BUNDLE_INFO_PLIST ${app_macos_info_plist}
            MACOSX_BUNDLE_GUI_IDENTIFIER "com.mosaic.app"
            MACOSX_BUNDLE_BUNDLE_NAME "Mosaic"
            MACOSX_BUNDLE_DISPLAY_NAME "Mosaic"
            MACOSX_BUNDLE_VERSION "1.0"
            MACOSX_BUNDLE_SHORT_VERSION_STRING "1.0"
    )

    mosaic_configure_build_info(MosaicAppBundle)

    # Copy Content directory to bundle Resources
    if(EXISTS "${content_dir}")
        add_custom_command(
            TARGET MosaicAppBundle POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_directory "${content_dir}" "$<TARGET_BUNDLE_DIR:MosaicAppBundle>/Contents/Resources/Content"
            VERBATIM
        )
    endif()

    # Note: Extensions are handled by mosaic_setup_target_extensions_auto() below
    # Note: .dylib files are copied separately below to avoid overwriting filtered extension.json files

    # Create Frameworks directory and copy required libraries
    add_custom_command(
        TARGET MosaicAppBundle POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_BUNDLE_DIR:MosaicAppBundle>/Contents/Frameworks"
        VERBATIM
    )
    
    add_custom_command(
        TARGET MosaicAppBundle POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy 
            $<TARGET_FILE:MosaicCore>
            $<TARGET_FILE:MosaicUI>
            "$<TARGET_BUNDLE_DIR:MosaicAppBundle>/Contents/Frameworks/"
        VERBATIM
    )

    # Copy all extension dylib files to Frameworks directory (for runtime linking)
    add_custom_command(
        TARGET MosaicAppBundle POST_BUILD
        COMMAND find "${MOSAIC_BINARIES_DIRECTORY}/Extensions" -name "*.dylib" -exec cp {} "$<TARGET_BUNDLE_DIR:MosaicAppBundle>/Contents/Frameworks/" ";"
        VERBATIM
    )

    # Set up RPATH for the bundle executable
    set_target_properties(
        MosaicAppBundle
        PROPERTIES
            BUILD_RPATH "${CMAKE_BINARY_DIR}/Code/MosaicCore;${CMAKE_BINARY_DIR}/Code/MosaicUI"
            INSTALL_RPATH "@executable_path/../Frameworks"
            BUILD_WITH_INSTALL_RPATH TRUE
    )
    
    # Configure extensions for the app bundle (build dependencies and copy logic)
    mosaic_setup_target_extensions_auto(MosaicAppBundle)
endif()
