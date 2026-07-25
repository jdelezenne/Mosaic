#include "Mosaic/Core/CoreModule.hpp"

#include "Mosaic/Builtins/Data/Archive.hpp"
#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Builtins/Data/Palette.hpp"
#include "Mosaic/Builtins/Data/Text.hpp"
#include "Mosaic/Builtins/Decoders/BinaryDecoder.hpp"
#include "Mosaic/Builtins/Decoders/TextDecoder.hpp"
#include "Mosaic/Builtins/Encoders/TextEncoder.hpp"
#include "Mosaic/Commands/CommandRegistry.hpp"
#include "Mosaic/Core/Commands/Commands.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Data/DataService.hpp"
#include "Mosaic/Extensions/ExtensionService.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Providers/CommandProvider.hpp"
#include "Mosaic/Providers/DataProvider.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ConsoleService.hpp"
#include "Mosaic/Services/HistoryService.hpp"
#include "Mosaic/Services/NotificationService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/Storage/FileStream.hpp"
#include "Mosaic/Storage/FileUtilities.hpp"
#include "Mosaic/Storage/Path.hpp"

#include <fstream>
#include <nlohmann/json.hpp>

namespace Mosaic
{
    bool CoreModule::initialize()
    {
        auto& systemService = getService<SystemService>();
        auto& providerService = getService<ProviderService>();
        auto& dataService = getService<Data::DataService>();

        // Register core settings
        if (auto settings = MOSAIC_SERVICE(SettingsService))
        {
            settings->registerSetting("data/persistResources", true);
            settings->registerSetting("console/useColors", true);
            settings->registerSetting("data/associations/decoders");
            settings->registerSetting("data/associations/encoders");
            settings->registerSetting("data/associations/documents");
        }

        {
            dataService.registerDataType(MOSAIC_TYPE_ID(Data::Text));
            dataService.registerDataType(MOSAIC_TYPE_ID(Data::Image));
            dataService.registerDataType(MOSAIC_TYPE_ID(Data::Palette));
            dataService.registerDataType(MOSAIC_TYPE_ID(Data::Archive));
        }

        dataService.registerEncodingOption({
            .key = "image.frameIndex",
            .description = "Select frame index for multi-frame images",
            .type = Data::EncodingOptionType::Integer,
            .defaultValue = static_cast<int64>(0),
        });

        {
            Data::DecoderInfo textDecoder{
                .id = "decoder.text",
                .types =
                    Data::DataType::make(
                        MOSAIC_TYPE_ID(Data::Text),
                        {
                            "txt",
                            "log",
                            "md",
                            "json",
                            "xml",
                        }),
                .create = []()
                {
                    return std::make_shared<TextDecoder>();
                },
            };

            Data::EncoderInfo textEncoder{
                .id = "encoder.text",
                .types = {
                    Data::DataType::make(
                        MOSAIC_TYPE_ID(Data::Text),
                        {
                            "txt",
                            "log",
                            "md",
                            "json",
                            "xml",
                        }),
                },
                .create = []()
                {
                    return Mosaic::makeUnique<TextEncoder>();
                },
            };

            providerService.registerProvider<DataProvider>(
                this,
                textDecoder,
                textEncoder);
        }

        {
            Data::DecoderInfo binaryDecoder{
                .id = "decoder.binary",
                .types = Data::DataType::make(
                    getTypeId<Vector<uint8>>(),
                    {}),
                .create = []()
                {
                    return std::make_shared<BinaryDecoder>();
                },
            };

            providerService.registerProvider<DataProvider>(
                this,
                binaryDecoder);
        }

        {
            Vector<CommandInfo> commands;

            commands.append({
                .id = "extension.load",
                .title = "Load Extension",
                .category = "extensions",
                .icon = "$(extensions)",
                .tooltip = "Load an extension by Name",
                .argumentRequirement = ArgumentRequirement::Required,
                .handler = [](CommandArguments const& args)
                {
                    if (args.isEmpty())
                    {
                        MOSAIC_LOG_WARNING("Extensions", "extension.load requires extension ID as first argument");
                        return;
                    }

                    String const extensionName = args[0];

                    auto extensionService = MOSAIC_SERVICE(ExtensionService);
                    MOSAIC_LOG_INFO("Extensions", "Loading extension via command: {}", extensionName);

                    auto const result = extensionService->loadExtensionByName(extensionName);

                    if (result.hasValue() || (result.isError() && result.getError() == ExtensionService::LoadExtensionError::AlreadyLoaded))
                    {
                        auto notificationService = MOSAIC_SERVICE(NotificationService);
                        if (notificationService)
                        {
                            notificationService->addTemporaryNotification(
                                "Extension Loaded",
                                "Successfully loaded extension: " + extensionName,
                                NotificationType::Success,
                                3);
                        }
                    }
                    else
                    {
                        auto notificationService = MOSAIC_SERVICE(NotificationService);
                        if (notificationService)
                        {
                            notificationService->addTemporaryNotification(
                                "Extension Load Failed",
                                "Failed to load extension: " + extensionName,
                                NotificationType::Error,
                                5);
                        }
                    }
                },
            });

            commands.append({
                .id = "extension.unload",
                .title = "Unload Extension",
                .category = "extensions",
                .icon = "$(close)",
                .tooltip = "Unload an extension by Name",
                .argumentRequirement = ArgumentRequirement::Required,
                .handler = [](CommandArguments const& args)
                {
                    if (args.isEmpty())
                    {
                        MOSAIC_LOG_WARNING("Extensions", "extension.unload requires extension ID as first argument");
                        return;
                    }

                    String const extensionName = args[0];
                    auto extensionService = MOSAIC_SERVICE(ExtensionService);

                    MOSAIC_LOG_INFO("Extensions", "Unloading extension via command: {}", extensionName);

                    extensionService->requestDeferredUnload(extensionName);

                    auto notificationService = MOSAIC_SERVICE(NotificationService);

                    if (notificationService)
                    {
                        notificationService->addTemporaryNotification(
                            "Unloading Extension",
                            "Unloading " + extensionName + "...",
                            NotificationType::Info,
                            2);
                    }
                },
            });

            auto provider = Mosaic::makeUnique<CommandProvider>(std::move(commands));
            providerService.registerProvider(this, std::move(provider));
        }

        if (auto consoleService = MOSAIC_SERVICE(Console::ConsoleService))
        {
            registerConsoleCommands(*consoleService);
            registerTypeCommands(*consoleService);
            registerExtensionCommands(*consoleService);
            registerDataCommands(*consoleService);
        }

        // Restore resources session
        if (auto settings = MOSAIC_SERVICE(SettingsService))
        {
            bool persist = settings->get<bool>("data/persistResources");
            if (persist)
            {
                String const appDir = systemService.getAppDataDirectory(settings->getAppName());
                if (!appDir.isEmpty())
                {
                    Path path = Path(appDir) / "session.json";
                    std::ifstream in{std::string(path.string())};

                    if (in.is_open())
                    {
                        try
                        {
                            if (in.peek() != std::ifstream::traits_type::eof())
                            {
                                nlohmann::json root;
                                in >> root;
                                if (root.contains("resources") && root["resources"].is_array())
                                {
                                    for (auto const& s : root["resources"])
                                    {
                                        int kind = s.value("kind", static_cast<int>(Data::ResourceKind::File));
                                        Data::ResourceLocation loc;
                                        loc.kind = static_cast<Data::ResourceKind>(kind);
                                        if (loc.kind == Data::ResourceKind::File)
                                        {
                                            loc.value = Data::FileLocation{s.value("path", "")};
                                        }
                                        else if (loc.kind == Data::ResourceKind::Url)
                                        {
                                            loc.value = Data::UrlLocation{s.value("url", "")};
                                        }
                                        else if (loc.kind == Data::ResourceKind::Archive)
                                        {
                                            uint64 base = s.value("base", 0);
                                            String entry = s.value("entry", "");
                                            loc.value = Data::ArchiveLocation{base, entry};
                                        }
                                        else
                                        {
                                            continue;
                                        }
                                        String dec = s.value("decoder", "");
                                        (void)dataService.openResource(loc, dec.isEmpty() ? Optional<String>{} : Optional<String>{dec});
                                    }
                                }
                            }
                        }
                        catch (...)
                        {
                            MOSAIC_LOG_WARNING("Core", "Failed to read session.json on resource restore");
                        }
                    }
                }
            }
        }

        // Hook live persistence
        if (auto settings = MOSAIC_SERVICE(SettingsService))
        {
            bool persist = settings->get<bool>("data/persistResources");
            if (persist)
            {
                dataService.setResourcesChangedCallback(
                    [&systemService, settings]()
                    {
                        try
                        {
                            String const appDir = systemService.getAppDataDirectory(settings->getAppName());
                            if (appDir.isEmpty())
                            {
                                return;
                            }

                            Path path = Path(appDir) / "session.json";
                            nlohmann::json root;
                            nlohmann::json resources = nlohmann::json::array();
                            auto allResources = getService<Data::DataService>().getAllResources();
                            std::sort(allResources.begin(), allResources.end());
                            for (auto id : allResources)
                            {
                                if (auto locOpt = getService<Data::DataService>().getResourceLocation(id))
                                {
                                    auto const& loc = locOpt.getValue();
                                    nlohmann::json j;
                                    j["kind"] = static_cast<int>(loc.kind);

                                    switch (loc.kind)
                                    {
                                        case Data::ResourceKind::File:
                                        {
                                            auto const& f = std::get<Data::FileLocation>(loc.value);
                                            j["path"] = f.absolutePath;
                                            break;
                                        }
                                        case Data::ResourceKind::Url:
                                        {
                                            auto const& u = std::get<Data::UrlLocation>(loc.value);
                                            j["url"] = u.url;
                                            break;
                                        }
                                        case Data::ResourceKind::Archive:
                                        {
                                            auto const& a = std::get<Data::ArchiveLocation>(loc.value);
                                            j["base"] = a.baseResourceId;
                                            j["entry"] = a.entryPath;
                                            break;
                                        }
                                        case Data::ResourceKind::Disk:
                                        {
                                            break;
                                        }
                                    }

                                    if (auto did = getService<Data::DataService>().getResourceDecoderId(id))
                                    {
                                        j["decoder"] = *did;
                                    }
                                    resources.push_back(j);
                                }
                            }

                            root["resources"] = resources;
                            FileUtilities::createDirectories(Path(appDir));
                            std::ofstream out(std::string(path.string()), std::ios::trunc);
                            if (out.is_open())
                            {
                                out << root.dump(2);
                            }
                        }
                        catch (...)
                        {
                            MOSAIC_LOG_WARNING("Core", "Failed to write session.json on resource change");
                        }
                    });
            }
        }

        return true;
    }

    void CoreModule::finalize()
    {
        auto systemService = MOSAIC_SERVICE(SystemService);
        auto settings = MOSAIC_SERVICE(SettingsService);
        auto& dataService = getService<Data::DataService>();

        if (settings != nullptr && systemService != nullptr)
        {
            bool persist = settings->get<bool>("data/persistResources");
            if (persist)
            {
                String const appDir = systemService->getAppDataDirectory(settings->getAppName());
                if (!appDir.isEmpty())
                {
                    Path path = Path(appDir) / "session.json";
                    try
                    {
                        nlohmann::json root;
                        nlohmann::json resources = nlohmann::json::array();

                        auto allResources = dataService.getAllResources();
                        std::sort(allResources.begin(), allResources.end());
                        for (auto id : allResources)
                        {
                            if (auto locOpt = dataService.getResourceLocation(id))
                            {
                                auto const& loc = locOpt.getValue();
                                nlohmann::json j;
                                j["kind"] = static_cast<int>(loc.kind);

                                switch (loc.kind)
                                {
                                    case Data::ResourceKind::File:
                                    {
                                        auto const& f = std::get<Data::FileLocation>(loc.value);
                                        j["path"] = f.absolutePath;
                                        break;
                                    }
                                    case Data::ResourceKind::Url:
                                    {
                                        auto const& u = std::get<Data::UrlLocation>(loc.value);
                                        j["url"] = u.url;
                                        break;
                                    }
                                    case Data::ResourceKind::Archive:
                                    {
                                        auto const& a = std::get<Data::ArchiveLocation>(loc.value);
                                        j["base"] = a.baseResourceId;
                                        j["entry"] = a.entryPath;
                                        break;
                                    }
                                    case Data::ResourceKind::Disk:
                                    {
                                        break;
                                    }
                                }

                                if (auto did = dataService.getResourceDecoderId(id))
                                {
                                    j["decoder"] = *did;
                                }
                                resources.push_back(j);
                            }
                        }

                        root["resources"] = resources;
                        FileUtilities::createDirectories(Path(appDir));
                        std::ofstream out(std::string(path.string()), std::ios::trunc);

                        if (out.is_open())
                        {
                            out << root.dump(2);
                        }
                    }
                    catch (...)
                    {
                        MOSAIC_LOG_WARNING("Core", "Failed to write session.json on finalize");
                    }
                }
            }
        }
    }
}

MOSAIC_MODULE(Mosaic::CoreModule, CoreModule)
