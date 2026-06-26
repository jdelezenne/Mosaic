set(target MosaicUI)

find_package(OpenGL REQUIRED)

set(sources
    Sources/Mosaic/UI/Common.hpp

    Sources/Mosaic/UI/Codicon/Utilities.cpp
    Sources/Mosaic/UI/Codicon/Codicon.hpp
    Sources/Mosaic/UI/Codicon/Mappings.hpp
    Sources/Mosaic/UI/Codicon/Constants.hpp

    Sources/Mosaic/UI/Breadcrumb.cpp
    Sources/Mosaic/UI/Breadcrumb.hpp
    Sources/Mosaic/UI/SearchBox.cpp
    Sources/Mosaic/UI/SearchBox.hpp
    Sources/Mosaic/UI/DropdownSearchBox.cpp
    Sources/Mosaic/UI/DropdownSearchBox.hpp
    Sources/Mosaic/UI/DropdownButton.cpp
    Sources/Mosaic/UI/DropdownButton.hpp
    Sources/Mosaic/UI/FilterDropdownButton.cpp
    Sources/Mosaic/UI/FilterDropdownButton.hpp
    Sources/Mosaic/UI/SplitButton.cpp
    Sources/Mosaic/UI/SplitButton.hpp

    Sources/Mosaic/UI/CommandPalette.cpp
    Sources/Mosaic/UI/CommandPalette.hpp
    Sources/Mosaic/UI/Keybindingservice.cpp
    Sources/Mosaic/UI/Keybindingservice.hpp
    Sources/Mosaic/UI/MenuRegistry.cpp
    Sources/Mosaic/UI/MenuRegistry.hpp
    Sources/Mosaic/UI/MenuService.cpp
    Sources/Mosaic/UI/MenuService.hpp
    Sources/Mosaic/UI/ToolBarRegistry.cpp
    Sources/Mosaic/UI/ToolBarRegistry.hpp
    Sources/Mosaic/UI/ToolBarService.cpp
    Sources/Mosaic/UI/ToolBarService.hpp

    Sources/Mosaic/UI/ViewType.hpp
    Sources/Mosaic/UI/ViewProvider.cpp
    Sources/Mosaic/UI/ViewProvider.hpp
    Sources/Mosaic/UI/View.cpp
    Sources/Mosaic/UI/View.hpp
    Sources/Mosaic/UI/ToolView.cpp
    Sources/Mosaic/UI/ToolView.hpp
    Sources/Mosaic/UI/DocumentView.cpp
    Sources/Mosaic/UI/DocumentView.hpp
    Sources/Mosaic/UI/ViewRegistry.cpp
    Sources/Mosaic/UI/ViewRegistry.hpp
    Sources/Mosaic/UI/ViewService.cpp
    Sources/Mosaic/UI/ViewService.hpp

    Sources/Mosaic/UI/LocalDockspace.cpp
    Sources/Mosaic/UI/LocalDockspace.hpp
    Sources/Mosaic/UI/MenuProvider.cpp
    Sources/Mosaic/UI/MenuProvider.hpp
    Sources/Mosaic/UI/PreviewProvider.cpp
    Sources/Mosaic/UI/PreviewProvider.hpp
    Sources/Mosaic/UI/KeybindingService.cpp
    Sources/Mosaic/UI/KeybindingService.hpp
    Sources/Mosaic/UI/KeybindingProvider.cpp
    Sources/Mosaic/UI/KeybindingProvider.hpp
    Sources/Mosaic/UI/UIFieldPropertySupport.hpp
    Sources/Mosaic/UI/FileContextMenu.cpp
    Sources/Mosaic/UI/FileContextMenu.hpp
    Sources/Mosaic/UI/ImageUtilities.cpp
    Sources/Mosaic/UI/ImageUtilities.hpp
    Sources/Mosaic/UI/LoadingSpinner.cpp
    Sources/Mosaic/UI/LoadingSpinner.hpp
    Sources/Mosaic/UI/ToolBarLayout.hpp

    Sources/Mosaic/UI/Utilities.cpp
    Sources/Mosaic/UI/Utilities.hpp
    Sources/Mosaic/UI/AsyncImageList.cpp
    Sources/Mosaic/UI/AsyncImageList.hpp
    Sources/Mosaic/UI/ExtensionIcon.cpp
    Sources/Mosaic/UI/ExtensionIcon.hpp
    Sources/Mosaic/UI/ColorConversion.cpp
    Sources/Mosaic/UI/ColorConversion.hpp
    Sources/Mosaic/UI/ImageCache.cpp
    Sources/Mosaic/UI/ImageCache.hpp

    Sources/Mosaic/UI/IWindowService.hpp
    Sources/Mosaic/UI/ThemeManager.cpp
    Sources/Mosaic/UI/ThemeManager.hpp
    Sources/Mosaic/UI/FontService.cpp
    Sources/Mosaic/UI/FontService.hpp
    Sources/Mosaic/UI/SettingsRenderers.cpp
    Sources/Mosaic/UI/Dialog.cpp
    Sources/Mosaic/UI/Dialog.hpp
    Sources/Mosaic/UI/InputDialog.cpp
    Sources/Mosaic/UI/InputDialog.hpp
    Sources/Mosaic/UI/NotificationPanel.cpp
    Sources/Mosaic/UI/NotificationPanel.hpp
    Sources/Mosaic/UI/VisualService.hpp

    Sources/Mosaic/UI/SettingsRendererRegistry.cpp
    Sources/Mosaic/UI/SettingsRendererRegistry.hpp
    Sources/Mosaic/UI/SettingRenderer.cpp
    Sources/Mosaic/UI/SettingRenderer.hpp
    Sources/Mosaic/UI/SettingsRendererProvider.cpp
    Sources/Mosaic/UI/SettingsRendererProvider.hpp

    Sources/Mosaic/Graphics/GraphicsUtilities.cpp
    Sources/Mosaic/Graphics/GraphicsUtilities.hpp

    Sources/Mosaic/UI/Platform/Platform.cpp
    Sources/Mosaic/UI/Platform/Platform.hpp
)

add_library(
    ${target}
    SHARED
    ${sources}
)

mosaic_setup_target(${target})

target_include_directories(
    ${target}
    PUBLIC
    "Sources"
)

target_compile_definitions(
    ${target}
    PUBLIC
    GL_SILENCE_DEPRECATION
)

target_link_libraries(
    ${target}
    PUBLIC
        MosaicCore
        OpenGL::GL
        imgui
)

set_target_properties(
    ${target}
    PROPERTIES
    FOLDER "Mosaic/Libraries"
)
