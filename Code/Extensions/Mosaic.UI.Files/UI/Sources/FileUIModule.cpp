#include "FileUIModule.hpp"
#include "FileService.hpp"

#include "Mosaic/Commands/CommandArguments.hpp"
#include "Mosaic/Commands/CommandService.hpp"
#include "Mosaic/Core/HashSet.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Data/DataService.hpp"
#include "Mosaic/Data/Decoder.hpp"
#include "Mosaic/Data/Encoder.hpp"
#include "Mosaic/Network/Url.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Providers/CommandProvider.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/HistoryService.hpp"
#include "Mosaic/Services/NotificationService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/Storage/FileStream.hpp"
#include "Mosaic/Storage/Path.hpp"
#include "Mosaic/UI/IWindowService.hpp"
#include "Mosaic/UI/SystemIconCache.hpp"
#include "Mosaic/UI/ViewService.hpp"

namespace
{
#ifdef __APPLE__
    void focusMainWindow()
    {
        GLFWwindow* window = glfwGetCurrentContext();
        if (window != nullptr)
        {
            glfwFocusWindow(window);
            glfwRequestWindowAttention(window);
        }
    }
#endif
}

namespace Mosaic
{
    bool FileUIModule::initialize()
    {
        ServiceContainer::get().registerService(std::make_unique<UI::FileService>());

        auto systemIconService = MOSAIC_SERVICE(SystemIconService);
        auto settingsService = MOSAIC_SERVICE(SettingsService);
        bool const useSystemIcons = settingsService->get<bool>("Mosaic.UI.Files/useSystemIcons");
        systemIconService->setUseSystemIconsEnabled(useSystemIcons);

        if (settingsService != nullptr)
        {
            useSystemIconsChangedHandle = settingsService->addSettingChangedCallback(
                "Mosaic.UI.Files/useSystemIcons",
                []()
                {
                    auto settingsService = MOSAIC_SERVICE(SettingsService);
                    auto systemIconService = MOSAIC_SERVICE(SystemIconService);
                    systemIconService->setUseSystemIconsEnabled(settingsService->get<bool>("Mosaic.UI.Files/useSystemIcons"));
                });
        }

        Vector<CommandInfo> commands;

        CommandInfo openDialogCommand{
            .id = "file.openFileDialog",
            .title = "Open File...",
            .category = "file",
            .icon = "📄",
            .tooltip = "Open a file from dialog",
            .paletteTitle = "Open File From Dialog",
            .handler = [](CommandArguments const&)
            {
                auto viewService = MOSAIC_SERVICE(UI::ViewService);
                auto& dataService = getService<Data::DataService>();
                auto systemService = MOSAIC_SERVICE(SystemService);
                auto commandService = MOSAIC_SERVICE(CommandService);
                auto notificationService = MOSAIC_SERVICE(NotificationService);

                Vector<std::pair<String, String>> filters;
                HashMap<String, HashSet<String>> typeToExtensions;

                for (auto const& docInfo : viewService->getRegistry().getAllDocumentViews())
                {
                    for (auto const& type : docInfo.supportedTypes)
                    {
                        TypeDescriptor const* typeDescriptor = TypeRegistry::get().findType(type);
                        if (typeDescriptor == nullptr)
                        {
                            continue;
                        }

                        auto const decoders = dataService.getDecodersForType(type);
                        for (auto const* info : decoders)
                        {
                            for (auto const& t : info->types)
                            {
                                if (!t.extension.isEmpty())
                                {
                                    typeToExtensions[typeDescriptor->name].insert(t.extension.getExtension());
                                }
                            }
                        }
                    }
                }

                for (auto const& [typeName, exts] : typeToExtensions)
                {
                    for (auto const& ext : exts)
                    {
                        filters.emplaceLast(typeName, ext);
                    }
                }

                viewService->setWindowFocused(false);
                String const selectedPath = systemService->showOpenFileDialog("Open File", "", filters);
                viewService->setWindowFocused(true);

#ifdef __APPLE__
                focusMainWindow();
#endif

                if (selectedPath.isEmpty())
                {
                    return;
                }

                CommandArguments openArgs;
                openArgs.append(selectedPath);
                bool ok = commandService->executeCommand("file.open", openArgs);
                if (notificationService)
                {
                    if (!ok)
                    {
                        notificationService->showTemporaryError("Failed to open file: " + selectedPath);
                    }
                }
            },
        };
        commands.append(std::move(openDialogCommand));

        CommandInfo openFolderDialogCommand{
            .id = "file.openFolderDialog",
            .title = "Open Folder...",
            .category = "file",
            .icon = "📁",
            .tooltip = "Open a folder in a Files view",
            .paletteTitle = "Open Folder from Dialog",
            .handler = [](CommandArguments const&)
            {
                auto systemService = MOSAIC_SERVICE(SystemService);
                auto commandService = MOSAIC_SERVICE(CommandService);
                auto notificationService = MOSAIC_SERVICE(NotificationService);

                String const selectedPath = systemService->showSelectDirectoryDialog("Open Folder", "");

#ifdef __APPLE__
                focusMainWindow();
#endif

                if (selectedPath.isEmpty())
                {
                    return;
                }

                bool const ok = commandService->executeCommand("folder.open", {selectedPath});
                if (notificationService)
                {
                    if (!ok)
                    {
                        notificationService->showTemporaryError("Failed to open folder: " + selectedPath);
                    }
                }
            },
        };
        commands.append(std::move(openFolderDialogCommand));

        CommandInfo openLocationDialogCommand{
            .id = "file.openLocationDialog",
            .title = "Open Location...",
            .category = "file",
            .icon = "🔗",
            .tooltip = "Open a URL",
            .paletteTitle = "Open Location from Dialog",
            .handler = [](CommandArguments const&)
            {
                auto windowService = MOSAIC_SERVICE(UI::IWindowService);

                UI::InputBoxOptions options;
                options.title = "Open Location";
                options.prompt = "Enter a URL";
                options.modal = true;
                options.validation = [](String const& input) -> UI::InputValidationResult
                {
                    UI::InputValidationResult result;
                    String const trimmed = StringUtilities::trim(input);

                    if (trimmed.isEmpty())
                    {
                        result.isValid = false;
                        result.errorMessage = "URL cannot be empty";
                        return result;
                    }

                    if (!Network::UrlUtilities::isValid(trimmed))
                    {
                        result.isValid = false;
                        result.errorMessage = "Enter a valid URL";
                    }

                    return result;
                };

                auto thenable = windowService->showInputBox(options);
                if (!thenable)
                {
                    return;
                }

                thenable->onResolve(
                    [](String const& value)
                    {
                        String const url = StringUtilities::trim(value);
                        if (url.isEmpty())
                        {
                            return;
                        }

                        if (auto commandService = MOSAIC_SERVICE(CommandService))
                        {
                            commandService->executeCommand("file.openLocation", {url});
                        }
                    });
            },
        };
        commands.append(std::move(openLocationDialogCommand));

        CommandInfo openLocationCommand{
            .id = "file.openLocation",
            .title = "Open Location",
            .category = "file",
            .icon = "🔗",
            .tooltip = "Open a URL",
            .paletteTitle = "Open Location",
            .argumentRequirement = ArgumentRequirement::Required,
            .handler = [](CommandArguments const& args)
            {
                if (args.isEmpty())
                {
                    return;
                }

                auto viewService = MOSAIC_SERVICE(UI::ViewService);
                auto notificationService = MOSAIC_SERVICE(NotificationService);

                String const url = StringUtilities::trim(args[0]);
                if (!Network::UrlUtilities::isValid(url))
                {
                    if (notificationService)
                    {
                        notificationService->showTemporaryError("Invalid URL: " + url);
                    }

                    return;
                }
                viewService->createDocumentView(url);
            },
        };
        commands.append(std::move(openLocationCommand));

        CommandInfo openFileCommand{
            .id = "file.open",
            .title = "Open File",
            .category = "file",
            .icon = "📄",
            .tooltip = "Open a file",
            .paletteTitle = "Open File",
            .argumentRequirement = ArgumentRequirement::Required,
            .handler = [](CommandArguments const& args)
            {
                if (args.isEmpty())
                {
                    return;
                }

                UI::ViewService* viewService = MOSAIC_SERVICE(UI::ViewService);

                String const path = args[0];
                if (!path.isEmpty())
                {
                    viewService->createDocumentView(path);
                }
            },
        };
        commands.append(std::move(openFileCommand));

        CommandInfo openFileWithCommand{
            .id = "file.openWith",
            .title = "Open File With",
            .category = "file",
            .icon = "📄",
            .tooltip = "Open a file with a specific provider",
            .paletteTitle = "Open File With",
            .argumentRequirement = ArgumentRequirement::Required,
            .handler = [](CommandArguments const& args)
            {
                if (args.getCount() < 2)
                {
                    return;
                }

                UI::ViewService* viewService = MOSAIC_SERVICE(UI::ViewService);

                String const path = args[0];
                String const providerId = args[1];
                if (!path.isEmpty() && !providerId.isEmpty())
                {
                    viewService->createDocumentView(path, nilOption, providerId);
                }
            },
        };
        commands.append(std::move(openFileWithCommand));

        CommandInfo openFolderCommand{
            .id = "folder.open",
            .title = "Open Folder",
            .category = "file",
            .icon = "📁",
            .tooltip = "Open a folder in a Files view",
            .paletteTitle = "Open Folder",
            .argumentRequirement = ArgumentRequirement::Required,
            .handler = [](CommandArguments const& args)
            {
                if (args.isEmpty())
                {
                    return;
                }

                String const path = args[0];
                if (path.isEmpty())
                {
                    return;
                }

                UI::ViewService* viewService = MOSAIC_SERVICE(UI::ViewService);

                String viewId = viewService->getFirstViewOfType("view.files");
                if (viewId.isEmpty())
                {
                    viewId = viewService->createView("view.files");

                    if (viewId.isEmpty())
                    {
                        return;
                    }
                }

                if (auto base = viewService->getView(viewId))
                {
                    base->openContext(path);
                    viewService->showView(viewId);
                    viewService->focusView(viewId);

                    if (auto fileService = MOSAIC_SERVICE(UI::FileService))
                    {
                        fileService->setActiveFilesView(viewId);
                    }

                    if (auto historyService = MOSAIC_SERVICE(HistoryService))
                    {
                        Data::ResourceLocation location;
                        location.kind = Data::ResourceKind::File;
                        location.value = Data::FileLocation{path};
                        historyService->addEntry(location);
                    }
                }
            },
        };
        commands.append(std::move(openFolderCommand));

        CommandInfo clearRecentCommand{
            .id = "file.clearRecent",
            .title = "Clear Recently Opened...",
            .category = "file",
            .icon = "$(trash)",
            .tooltip = "Clear the list of recently opened files and folders",
            .paletteTitle = "Clear Recently Opened",
            .handler = [](CommandArguments const&)
            {
                auto historyService = MOSAIC_SERVICE(HistoryService);
                auto windowService = MOSAIC_SERVICE(UI::IWindowService);

                if (historyService == nullptr || windowService == nullptr)
                {
                    return;
                }

                auto thenable = windowService->showWarningMessage(
                    "Do you want to clear all recently opened files and folders?",
                    Vector<String>{"Cancel", "Clear"});

                if (!thenable)
                {
                    return;
                }

                thenable->onResolve(
                    [historyService](String const& choice)
                    {
                        if (choice == "Clear")
                        {
                            historyService->removeAll();
                        }
                    });
            },
        };
        commands.append(std::move(clearRecentCommand));

        // Get icons from document view types if available
        String textIcon;
        String hexIcon;

        if (auto viewService = tryGetService<UI::ViewService>())
        {
            if (auto const* info = viewService->getRegistry().getDocumentView("document.text"))
            {
                if (!info->icon.isEmpty())
                {
                    textIcon = info->icon;
                }
            }

            if (auto const* info = viewService->getRegistry().getDocumentView("document.hex"))
            {
                if (!info->icon.isEmpty())
                {
                    hexIcon = info->icon;
                }
            }
        }

        CommandInfo openAsTextCommand{
            .id = "document.openAs.text",
            .title = "Text",
            .category = "file",
            .icon = textIcon,
            .tooltip = "Open as Text",
            .paletteTitle = "Open As Text",
            .argumentRequirement = ArgumentRequirement::Required,
            .handler = [](CommandArguments const& args)
            {
                if (args.isEmpty())
                {
                    return;
                }

                auto viewService = MOSAIC_SERVICE(UI::ViewService);

                viewService->createDocumentView(args[0], nilOption, "document.text", "decoder.text");
            },
        };
        commands.append(std::move(openAsTextCommand));

        CommandInfo openAsBinaryCommand{
            .id = "document.openAs.binary",
            .title = "Binary",
            .category = "file",
            .icon = hexIcon,
            .tooltip = "Open as Binary",
            .paletteTitle = "Open As Binary",
            .argumentRequirement = ArgumentRequirement::Required,
            .handler = [](CommandArguments const& args)
            {
                if (args.isEmpty())
                {
                    return;
                }

                auto viewService = MOSAIC_SERVICE(UI::ViewService);

                viewService->createDocumentView(args[0], nilOption, "document.hex", "decoder.binary");
            },
        };
        commands.append(std::move(openAsBinaryCommand));

        CommandInfo convertFileCommand{
            .id = "file.convert",
            .title = "Convert File",
            .category = "file",
            .icon = "$(arrow-swap)",
            .tooltip = "Convert file to another format",
            .paletteTitle = "Convert File",
            .argumentRequirement = ArgumentRequirement::Required,
            .handler = [](CommandArguments const& args)
            {
                if (args.isEmpty())
                {
                    return;
                }

                String const sourcePath = args[0];
                
                auto dataService = MOSAIC_SERVICE(Data::DataService);
                auto windowService = MOSAIC_SERVICE(UI::IWindowService);
                auto systemService = MOSAIC_SERVICE(SystemService);
                auto notificationService = MOSAIC_SERVICE(NotificationService);

                if (dataService == nullptr || windowService == nullptr || systemService == nullptr)
                {
                    return;
                }

                String extension = Path(sourcePath).extension();
                if (extension.startsWith('.'))
                {
                    extension = extension.substring(1);
                }

                Vector<Data::DecoderInfo const*> decoders = dataService->getDecodersForExtension(Data::FileExtension(extension));
                if (decoders.isEmpty())
                {
                    if (notificationService)
                    {
                        notificationService->showTemporaryError("No decoder available for this file format");
                    }
                    return;
                }

                TypeId sourceTypeId = decoders.front()->types.front().typeId;
                Vector<Data::EncoderInfo const*> allEncoders = dataService->getAllEncoders();

                HashSet<String> availableFormats;
                for (auto const* encoder : allEncoders)
                {
                    for (auto const& encoderType : encoder->types)
                    {
                        if (encoderType.typeId == sourceTypeId)
                        {
                            availableFormats.insert(encoderType.extension.getExtension());
                        }
                    }
                }

                if (availableFormats.isEmpty())
                {
                    if (notificationService)
                    {
                        notificationService->showTemporaryError("No encoders available for conversion");
                    }
                    return;
                }

                Vector<String> formatOptions;
                for (auto const& format : availableFormats)
                {
                    formatOptions.append(format);
                }
                std::sort(formatOptions.begin(), formatOptions.end());

                auto selectedIndex = std::make_shared<int>(-1);

                UI::CustomDialogOptions dialogOptions;
                dialogOptions.title = "Select Target Format";
                dialogOptions.modal = true;
                dialogOptions.minWidth = 300.0f;
                dialogOptions.minHeight = 250.0f;
                dialogOptions.maxHeightFraction = 0.6f;
                dialogOptions.autoResize = false;

                Vector<UI::CustomDialogButton> buttons;
                buttons.append(UI::CustomDialogButton{
                    .text = "Cancel",
                    .isPrimary = false,
                    .isCloseAffordance = true,
                    .action = []() -> Optional<String>
                    {
                        return makeOptional<String>("cancel");
                    }});
                buttons.append(UI::CustomDialogButton{
                    .text = "OK",
                    .isPrimary = true,
                    .isCloseAffordance = false,
                    .action = [selectedIndex]() -> Optional<String>
                    {
                        if (*selectedIndex < 0)
                        {
                            return std::nullopt;
                        }
                        return makeOptional<String>("ok");
                    }});

                auto formatThenable = windowService->showCustomDialog(
                    dialogOptions,
                    [formatOptions, selectedIndex](ImVec2 const& contentSize) -> bool
                    {
                        if (ImGui::beginChild("FormatList", contentSize, ImGui::ChildFlags::Borders))
                        {
                            for (int i = 0; i < static_cast<int>(formatOptions.getCount()); ++i)
                            {
                                bool isSelected = (i == *selectedIndex);
                                if (ImGui::selectable(formatOptions[static_cast<usize>(i)], isSelected, ImGui::SelectableFlags::AllowDoubleClick))
                                {
                                    *selectedIndex = i;
                                }
                            }
                            ImGui::endChild();
                        }
                        return false;
                    },
                    buttons);

                if (!formatThenable)
                {
                    return;
                }

                String viewIdForRefresh;
                if (args.getCount() >= 2)
                {
                    viewIdForRefresh = args[1];
                }

                formatThenable->onResolve(
                    [sourcePath, dataService, systemService, notificationService, formatOptions, selectedIndex, viewIdForRefresh](String const& result)
                    {
                        if (result != "ok" || *selectedIndex < 0 || *selectedIndex >= static_cast<int>(formatOptions.getCount()))
                        {
                            return;
                        }

                        String const selectedFormat = formatOptions[static_cast<usize>(*selectedIndex)];

                        Path const sourcePathObj(sourcePath);
                        String const sourceFileName = sourcePathObj.filename();
                        String const baseName = sourcePathObj.stem();
                        String const defaultOutputName = baseName + "." + selectedFormat;
                        Path const sourceDirPath = sourcePathObj.parentPath();
                        String const sourceDir = sourceDirPath.string();

                        Vector<std::pair<String, String>> filters;
                        filters.emplaceLast(StringUtilities::toUpper(selectedFormat) + " File", selectedFormat);

                        Path const fullPath = sourceDirPath / Path(defaultOutputName);
                        String outputPath = systemService->showSaveFileDialog("Save Converted File", fullPath.string(), filters);

                        if (outputPath.isEmpty())
                        {
                            return;
                        }

                        Data::ResourceLocation sourceLocation;
                        sourceLocation.kind = Data::ResourceKind::File;
                        sourceLocation.value = Data::FileLocation{sourcePath};

                        auto resourceResult = dataService->openResource(sourceLocation);
                        if (resourceResult.isError())
                        {
                            if (notificationService)
                            {
                                notificationService->showTemporaryError("Failed to open source file");
                            }
                            return;
                        }

                        Data::DataService::ResourceId resourceId = resourceResult.getValue();
                        auto decoderOpt = dataService->getResourceDecoder(resourceId);
                        if (!decoderOpt.hasValue())
                        {
                            dataService->closeResource(resourceId);
                            if (notificationService)
                            {
                                notificationService->showTemporaryError("Failed to decode source file");
                            }
                            return;
                        }

                        Data::Decoder* decoder = decoderOpt.getValue();
                        String sourceExtension = Path(sourcePath).extension();
                        if (sourceExtension.startsWith('.'))
                        {
                            sourceExtension = sourceExtension.substring(1);
                        }

                        auto decoders = dataService->getDecodersForExtension(Data::FileExtension(sourceExtension));
                        if (decoders.isEmpty())
                        {
                            dataService->closeResource(resourceId);
                            if (notificationService)
                            {
                                notificationService->showTemporaryError("Failed to determine source file type");
                            }
                            return;
                        }

                        TypeId typeId = decoders.front()->types.front().typeId;
                        Data::DataType dataType{typeId, Data::FileExtension(selectedFormat)};
                        
                        auto encoder = dataService->createEncoderForTypeAndExtension(dataType, selectedFormat);
                        if (encoder == nullptr)
                        {
                            dataService->closeResource(resourceId);
                            if (notificationService)
                            {
                                notificationService->showTemporaryError("Failed to create encoder for target format");
                            }
                            return;
                        }

                        auto outStream = std::make_shared<FileStream>();
                        if (!outStream->open(Path(outputPath), FileMode::Write))
                        {
                            dataService->closeResource(resourceId);
                            if (notificationService)
                            {
                                notificationService->showTemporaryError("Failed to create output file");
                            }
                            return;
                        }

                        Data::EncodingContext context;
                        context.type = dataType;
                        context.decoder = decoder;
                        context.stream = outStream.get();
                        context.extension = Data::FileExtension(selectedFormat);

                        auto initResult = encoder->initialize(context);
                        if (initResult.isError())
                        {
                            outStream->close();
                            dataService->closeResource(resourceId);
                            if (notificationService)
                            {
                                notificationService->showTemporaryError("Failed to initialize encoder");
                            }
                            return;
                        }

                        auto encodeResult = encoder->encode();
                        encoder->finalize();
                        outStream->close();
                        dataService->closeResource(resourceId);

                        if (encodeResult.isError())
                        {
                            if (notificationService)
                            {
                                notificationService->showTemporaryError("Failed to convert file");
                            }
                            return;
                        }

                        if (notificationService)
                        {
                            notificationService->showTemporarySuccess("File converted successfully");
                        }

                        if (!viewIdForRefresh.isEmpty())
                        {
                            auto commandService = MOSAIC_SERVICE(CommandService);
                            if (commandService != nullptr)
                            {
                                commandService->executeCommand("view.refresh", {viewIdForRefresh});
                            }
                        }
                    });
            },
        };
        commands.append(std::move(convertFileCommand));

        CommandInfo convertFileViewCommand{
            .id = "fileView.convert",
            .title = "Convert",
            .category = "file",
            .icon = "$(arrow-swap)",
            .tooltip = "Convert file to another format",
            .paletteTitle = "Convert File",
            .argumentRequirement = ArgumentRequirement::Required,
            .handler = [](CommandArguments const& args)
            {
                if (args.isEmpty())
                {
                    return;
                }

                String const viewId = args[0];
                auto viewService = MOSAIC_SERVICE(UI::ViewService);
                auto commandService = MOSAIC_SERVICE(CommandService);

                if (viewService == nullptr || commandService == nullptr)
                {
                    return;
                }

                auto* view = viewService->getView(viewId);
                auto* fileSystemView = dynamic_cast<UI::IFileSystemView*>(view);

                if (fileSystemView == nullptr)
                {
                    return;
                }

                Vector<FileEntry> selection = fileSystemView->getSelectedFiles();
                if (selection.isEmpty())
                {
                    return;
                }

                for (auto const& entry : selection)
                {
                    if (!entry.isDirectory())
                    {
                        commandService->executeCommand("file.convert", {entry.path, viewId});
                    }
                }
            },
        };
        commands.append(std::move(convertFileViewCommand));

        auto providerService = MOSAIC_SERVICE(ProviderService);
        auto provider = std::make_unique<CommandProvider>(std::move(commands));
        providerService->registerProvider(this, std::move(provider));
        return true;
    }

    void FileUIModule::finalize()
    {
        if (useSystemIconsChangedHandle != INVALID_CALLBACK_HANDLE)
        {
            if (auto settingsService = MOSAIC_SERVICE(SettingsService))
            {
                settingsService->removeSettingChangedCallback(useSystemIconsChangedHandle);
            }
            useSystemIconsChangedHandle = INVALID_CALLBACK_HANDLE;
        }

        if (auto fileService = MOSAIC_SERVICE(UI::FileService))
        {
            fileService->finalize();
        }
        ServiceContainer::get().unregisterService<UI::FileService>();
    }
}

MOSAIC_MODULE(Mosaic::FileUIModule, FileUIModule)
