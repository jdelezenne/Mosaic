set(target MosaicWorkspace)

set(sources
    Sources/Mosaic/Application.cpp
    Sources/Mosaic/Application.hpp
    Sources/Mosaic/UI/QuitConfirmationDialog.cpp
    Sources/Mosaic/UI/QuitConfirmationDialog.hpp
    Sources/Mosaic/UI/MainWindow.cpp
    Sources/Mosaic/UI/MainWindow.hpp

    Sources/Mosaic/UI/SystemIconCache.cpp
    Sources/Mosaic/UI/SystemIconCache.hpp   
    Sources/Mosaic/UI/IconHelpers.cpp
    Sources/Mosaic/UI/IconHelpers.hpp
    Sources/Mosaic/UI/WindowService.cpp
    Sources/Mosaic/UI/WindowService.hpp
    
    Sources/Mosaic/Extensions/WorkspaceModule.cpp
    Sources/Mosaic/Extensions/WorkspaceModule.hpp
    Sources/Mosaic/Extensions/WorkspaceCommands.cpp
    Sources/Mosaic/Extensions/WorkspaceSettings.cpp
    
    Sources/Mosaic/UI/Layout/LayoutManagerService.cpp
    Sources/Mosaic/UI/Layout/LayoutManagerService.hpp
    Sources/Mosaic/UI/Layout/LayoutManagerDialog.cpp
    Sources/Mosaic/UI/Layout/LayoutManagerDialog.hpp

    Sources/Mosaic/UI/AboutDialog.cpp
    Sources/Mosaic/UI/AboutDialog.hpp
    Sources/Mosaic/UI/SplashWindow.cpp
    Sources/Mosaic/UI/SplashWindow.hpp
)

add_library(
    ${target}
    SHARED
    ${sources}
)

mosaic_setup_target(
    ${target}
)

target_include_directories(
    ${target}
    PUBLIC
    "Sources"
)

target_link_libraries(
    ${target}
    PUBLIC
    MosaicUI
)

set_target_properties(
    ${target}
    PROPERTIES
    OUTPUT_NAME "Mosaic"
    FOLDER "Mosaic/Libraries"
)
