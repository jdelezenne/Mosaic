#pragma once

#include "Mosaic/Storage/FileInfo.hpp"
#include "Mosaic/UI/ViewRegistry.hpp"

#include <functional>

namespace Mosaic::UI
{
    /// Reusable file context menu builder for common file operations.
    /// Provides standard operations (Open, Open With, Open As, Reveal, Terminal)
    /// and allows consumers to append custom menu items.
    class FileContextMenu
    {
    public:
        // Callback types
        using FileActionCallback = std::function<void(FileInfo const& file, String const& action)>;
        using ProviderChoicesCallback = std::function<Vector<ViewRegistry::ProviderInfo>(String const& filePath)>;
        using CustomMenuCallback = std::function<void(FileInfo const& file)>;

        struct Config
        {
            // Only for custom actions and provider choices
            ProviderChoicesCallback onGetProviderChoices = nullptr;
            CustomMenuCallback beforeStandardItems = nullptr;
            CustomMenuCallback afterStandardItems = nullptr;

            // Feature flags
            bool showOpenWith = true;
            bool showOpenAs = true;
            bool showOpenEnclosingFolder = true;  // Show "Show in Enclosing Folder" (not for FilesView)
            bool showRevealExplore = true;
            bool showTerminal = true;
            bool showProperties = true;  // Show system properties
            bool showSystemDefault = true;
        };

    private:
        Config settings;

    public:
        explicit FileContextMenu(Config const& configuration);

        /// Renders the complete file context menu for the given file.
        /// Call this from within an ImGui popup context.
        void render(FileInfo const& file);

    private:
        void renderStandardFileOperations(FileInfo const& file);
        void renderOpenWithSubmenu(FileInfo const& file);
        void renderOpenAsSubmenu(FileInfo const& file);
        void renderSystemOperations(FileInfo const& file);

        String getOpenIcon(FileInfo const& file);
    };
}
