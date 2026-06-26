#if 0
#include "Mosaic/UI/FileContextMenu.hpp"
#include "Mosaic/Extensions/ExtensionService.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/ViewService.hpp"

#include "Mosaic/UI/Common.hpp"

#include "Mosaic/Storage/FileUtilities.hpp"
#include "Mosaic/Storage/Path.hpp"

namespace Mosaic::UI
{
    FileContextMenu::FileContextMenu(Config const& configuration)
        : settings(configuration)
    {
    }

    void FileContextMenu::render(FileInfo const& file)
    {
        // Custom items before standard operations
        if (settings.beforeStandardItems)
        {
            settings.beforeStandardItems(file);
            ImGui::separator();
        }

        // Standard file operations
        renderStandardFileOperations(file);

        // Custom items after standard operations
        if (settings.afterStandardItems)
        {
            ImGui::separator();
            settings.afterStandardItems(file);
        }
    }

    void FileContextMenu::renderStandardFileOperations(FileInfo const& file)
    {
        // Open (primary action) - handled directly via ServiceLocator
        String openIcon = getOpenIcon(file);
        if (ImGui::menuItem((openIcon + " Open")))
        {
            MOSAIC_WITH_SERVICE(ViewService, {
                service->createDocumentView(file.fullPath);
            });
        }

        // Directory-specific options
        if (file.isDirectory())
        {
            if (ImGui::menuItem("📑 Open in New Tab"))
            {
                MOSAIC_WITH_SERVICE(ViewService, {
                    service->createDocumentView(file.fullPath);
                });
            }

            if (ImGui::menuItem("🎮 Open As Game"))
            {
                // Open the selected folder as a Game view (runs detection)
                if (FileUtilities::isDirectory(file.fullPath))
                {
                    MOSAIC_WITH_SERVICE(ViewService, {
                        service->createDocumentView(file.fullPath);
                    });
                }
            }
        }

        // File-specific options
        if (!file.isDirectory())
        {
            // Open With submenu
            if (settings.showOpenWith)
            {
                renderOpenWithSubmenu(file);
            }

            // Open As submenu
            if (settings.showOpenAs)
            {
                renderOpenAsSubmenu(file);
            }
        }

        // System operations
        renderSystemOperations(file);
    }

    void FileContextMenu::renderOpenWithSubmenu(FileInfo const& file)
    {
        if (ImGui::beginMenu("📂 Open With"))
        {
            if (settings.onGetProviderChoices)
            {
                auto providerChoices = settings.onGetProviderChoices(file.fullPath);

                if (!providerChoices.isEmpty())
                {
                    // Show all available providers, default first
                    for (const auto& choice : providerChoices)
                    {
                        String menuLabel = choice.name;

                        if (ImGui::menuItem(menuLabel))
                        {
                            // Handle provider selection directly via ServiceContainer
                            MOSAIC_WITH_SERVICE(ViewService, {
                                service->createDocumentViewWithProvider(file.fullPath, choice.id);
                            });
                        }
                    }

                    ImGui::separator();
                }
            }

            if (settings.showSystemDefault && ImGui::menuItem("System Default"))
            {
                // Open with system default application
                MOSAIC_WITH_SERVICE(SystemService, {
                    service->openFile(file.fullPath);
                });
            }
            ImGui::endMenu();
        }
    }

    void FileContextMenu::renderOpenAsSubmenu(FileInfo const& file)
    {
        if (ImGui::beginMenu("📝 Open As"))
        {
            if (ImGui::menuItem("📄 Text"))
            {
                // Force TextView using text provider (bypass canHandleDocument check)
                MOSAIC_WITH_SERVICE(ViewService, {
                    service->forceDocumentViewWithProvider(file.fullPath, "mosaic.core.text");
                });
            }

            if (ImGui::menuItem("🔢 Binary"))
            {
                // Force HexView using binary provider (bypass canHandleDocument check)
                MOSAIC_WITH_SERVICE(ViewService, {
                    service->forceDocumentViewWithProvider(file.fullPath, "mosaic.core.binary");
                });
            }

            ImGui::endMenu();
        }
    }

    void FileContextMenu::renderSystemOperations(FileInfo const& file)
    {
        bool hasAnySystemOp = settings.showOpenEnclosingFolder || settings.showRevealExplore || settings.showTerminal || settings.showProperties;
        if (!hasAnySystemOp)
        {
            return;
        }

        ImGui::separator();

        // Show in Enclosing Folder - opens a FilesView and selects the file
        if (settings.showOpenEnclosingFolder)
        {
            if (ImGui::menuItem("📂 Show in Enclosing Folder"))
            {
                MOSAIC_WITH_SERVICE(ViewService, {
                    service->showInEnclosingFolder(file.fullPath);
                });
            }
        }

        // Reveal/Explore - handle directly via SystemService
        if (settings.showRevealExplore)
        {
#if defined(MOSAIC_PLATFORM_WINDOWS)
            String revealLabel = "📁 Show in Explorer";
#elif defined(MOSAIC_PLATFORM_MACOS)
            String revealLabel = "📁 Reveal in Finder";
#else
            String revealLabel = "📁 Show in File Manager";
#endif

            if (ImGui::menuItem(revealLabel))
            {
                MOSAIC_WITH_SERVICE(SystemService, {
                    service->showInFileExplorer(file.fullPath);
                });
            }
        }

        // Terminal/Command Prompt - handle directly via SystemService
        if (settings.showTerminal)
        {
#if defined(MOSAIC_PLATFORM_WINDOWS)
            String terminalLabel = "⌨️ Open Command Prompt Here";
#else
            String terminalLabel = "⌨️ Open Terminal Here";
#endif

            if (ImGui::menuItem(terminalLabel))
            {
                MOSAIC_WITH_SERVICE(SystemService, {
                    String directoryPath = file.isDirectory() ? file.fullPath : Path(file.fullPath).parentPath().string();
                    service->openTerminalAt(directoryPath);
                });
            }
        }

        // Properties - show system file properties
        if (settings.showProperties)
        {
            if (ImGui::menuItem("📄 Show Properties"))
            {
                MOSAIC_WITH_SERVICE(SystemService, {
                    service->showFileProperties(file.fullPath);
                });
            }
        }
    }

    String FileContextMenu::getOpenIcon(FileInfo const& file)
    {
        if (file.isDirectory())
        {
            return "📂";
        }

        // Use extension service for better icon detection via ServiceContainer
        if (auto* extService = MOSAIC_SERVICE(ExtensionService))
        {
            if (extService->hasProviderForFile(file.fullPath, "image"))
                return "🖼️";
            else if (extService->hasProviderForFile(file.fullPath, "scene"))
                return "📦";
            else if (extService->hasProviderForFile(file.fullPath, "archive"))
                return "🗜️";
            else if (extService->hasProviderForFile(file.fullPath, "diskimage"))
                return "💽";
            else if (extService->hasProviderForFile(file.fullPath, "text"))
                return "📄";
        }

        // Default file icon
        return "📄";
    }
}
#endif
