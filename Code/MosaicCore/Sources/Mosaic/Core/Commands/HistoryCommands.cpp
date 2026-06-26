#include "HistoryCommands.hpp"

#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Core/TypeInfo/TypeRegistry.hpp"
#include "Mosaic/Data/DataService.hpp"
#include "Mosaic/Services/ConsoleSpinner.hpp"
#include "Mosaic/Services/ConsoleWriter.hpp"
#include "Mosaic/Services/HistoryService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

#include <chrono>
#include <ctime>
#include <future>

namespace Mosaic
{
    using Console::CommandContext;
    using Console::CommandResult;

    namespace
    {
        String formatTimestamp(int64 timestamp)
        {
            if (timestamp == 0)
            {
                return "Unknown";
            }

            auto timePoint = std::chrono::system_clock::from_time_t(static_cast<time_t>(timestamp));
            auto now = std::chrono::system_clock::now();
            auto diff = std::chrono::duration_cast<std::chrono::seconds>(now - timePoint).count();

            if (diff < 60)
            {
                return "Just now";
            }
            else if (diff < 3600)
            {
                int64 minutes = diff / 60;
                return StringUtilities::toString(minutes) + (minutes == 1 ? " minute ago" : " minutes ago");
            }
            else if (diff < 86400)
            {
                int64 hours = diff / 3600;
                return StringUtilities::toString(hours) + (hours == 1 ? " hour ago" : " hours ago");
            }
            else if (diff < 604800)
            {
                int64 days = diff / 86400;
                return StringUtilities::toString(days) + (days == 1 ? " day ago" : " days ago");
            }
            else
            {
                auto tt = std::chrono::system_clock::to_time_t(timePoint);
                std::tm tm = *std::localtime(&tt);
                char buffer[32];
                std::strftime(buffer, sizeof(buffer), "%Y-%m-%d", &tm);
                return String(buffer);
            }
        }

        String formatLocation(Data::ResourceLocation const& location)
        {
            switch (location.kind)
            {
                case Data::ResourceKind::File:
                {
                    auto const& f = std::get<Data::FileLocation>(location.value);
                    return f.absolutePath;
                }
                case Data::ResourceKind::Url:
                {
                    auto const& u = std::get<Data::UrlLocation>(location.value);
                    return u.url;
                }
                case Data::ResourceKind::Archive:
                {
                    auto const& a = std::get<Data::ArchiveLocation>(location.value);
                    return StringUtilities::toString(a.baseResourceId) + " : " + a.entryPath;
                }
                case Data::ResourceKind::Disk:
                {
                    auto const& d = std::get<Data::DiskLocation>(location.value);
                    if (!d.fileSystemPath.isEmpty())
                    {
                        return String("disk:") + d.fileSystemPath;
                    }
                    else if (!d.volumeLabel.isEmpty())
                    {
                        return String("disk:") + d.volumeLabel;
                    }
                    else
                    {
                        return String("disk:partition#") + StringUtilities::toString(d.partitionIndex);
                    }
                }
            }
            return "Unknown";
        }

        String getKindName(Data::ResourceKind kind)
        {
            switch (kind)
            {
                case Data::ResourceKind::File: return "File";
                case Data::ResourceKind::Url: return "URL";
                case Data::ResourceKind::Archive: return "Archive";
                case Data::ResourceKind::Disk: return "Disk";
            }
            return "Unknown";
        }
    }

    void registerHistoryCommands(Console::ConsoleCommandBuilder& data)
    {
        auto history = data.subcommand("history", "Resource history management");

        history
            .subcommand("list", "List recent resource history")
            .flag('v', "verbose", "Show detailed information", false)
            .onInvoke(
                [](CommandContext const& context) -> CommandResult
                {
                    auto historyService = MOSAIC_SERVICE(HistoryService);
                    if (historyService == nullptr)
                    {
                        return CommandResult::makeError("History service not available");
                    }

                    auto const& entries = historyService->getEntries();
                    if (entries.isEmpty())
                    {
                        Console::writeLine("No history entries");
                        return CommandResult::makeSuccess();
                    }

                    bool verbose = context.getFlag("verbose");

                    Console::writeLine(
                        String("Recent History (") + StringUtilities::toString(static_cast<uint64>(entries.getCount())) + " entries):");
                    Console::IndentScope scope;

                    for (usize i = 0; i < entries.getCount(); ++i)
                    {
                        auto const& entry = entries[i];

                        Console::write("[" + StringUtilities::toString(static_cast<uint64>(i)) + "] ");

                        if (verbose)
                        {
                            Console::writeLine();
                            Console::IndentScope entryScope;
                            Console::writeLine("Kind: " + getKindName(entry.location.kind));
                            Console::writeLine("Location: " + formatLocation(entry.location));
                            if (!entry.decoderId.isEmpty())
                            {
                                Console::writeLine("Decoder: " + entry.decoderId);
                            }
                            Console::writeLine("Time: " + formatTimestamp(entry.timestamp));
                        }
                        else
                        {
                            Console::write(getKindName(entry.location.kind) + " - " + formatLocation(entry.location));
                            if (!entry.decoderId.isEmpty())
                            {
                                Console::write(" (" + entry.decoderId + ")");
                            }
                            Console::writeLine();
                        }
                    }

                    return CommandResult::makeSuccess();
                });

        history
            .subcommand("open", "Open a resource from history")
            .arg("index", "History entry index", true)
            .onInvoke(
                [](CommandContext const& context) -> CommandResult
                {
                    if (context.positionals.isEmpty())
                    {
                        return CommandResult::makeError("Usage: data history open <index>");
                    }

                    auto historyService = MOSAIC_SERVICE(HistoryService);
                    if (historyService == nullptr)
                    {
                        return CommandResult::makeError("History service not available");
                    }

                    auto indexOpt = StringUtilities::tryParseUInt64(context.positionals[0]);
                    if (!indexOpt.hasValue())
                    {
                        return CommandResult::makeError("Invalid index");
                    }

                    usize index = static_cast<usize>(indexOpt.getValue());
                    auto entryOpt = historyService->getEntry(index);
                    if (!entryOpt.hasValue())
                    {
                        return CommandResult::makeError("Invalid history index");
                    }

                    auto const& entry = entryOpt.getValue();
                    auto& dataService = getService<Data::DataService>();

                    Optional<String> decoderId;
                    if (!entry.decoderId.isEmpty())
                    {
                        decoderId = entry.decoderId;
                    }

                    Result<Data::DataService::ResourceId, Data::DataServiceError> result;

                    if (entry.location.kind == Data::ResourceKind::Url)
                    {
                        Console::ConsoleSpinner spinner("Opening from history...");
                        spinner.start();

                        auto future = dataService.openResourceAsync(entry.location, decoderId);
                        while (future.wait_for(std::chrono::milliseconds(50)) != std::future_status::ready)
                        {
                            spinner.update();
                        }

                        result = future.get();
                        spinner.stop(result.hasValue() ? String("Resource opened") : String("Failed to open"));
                    }
                    else
                    {
                        result = dataService.openResource(entry.location, decoderId);
                    }

                    if (result.isError())
                    {
                        return CommandResult::makeError(String("Failed to open: ") + Data::dataServiceErrorToString(result.getError()));
                    }

                    auto resourceId = result.getValue();
                    auto decoderOpt = dataService.getResourceDecoder(resourceId);
                    if (!decoderOpt.hasValue() || decoderOpt.getValue() == nullptr)
                    {
                        return CommandResult::makeError("Resource opened but decoder unavailable");
                    }

                    auto decoder = decoderOpt.getValue();
                    TypeId typeId = decoder->getTypeId();
                    auto typeDescriptor = TypeRegistry::get().findType(typeId);

                    Console::writeLine(
                        String("Loaded Resource: ") + StringUtilities::toString(resourceId) + " (" +
                        (typeDescriptor ? typeDescriptor->name : String("Unknown")) + " using " +
                        decoder->getDecoderId() + ")");

                    return CommandResult::makeSuccess();
                });

        history
            .subcommand("remove", "Remove entry from history")
            .arg("index", "History entry index or 'all'", true)
            .onInvoke(
                [](CommandContext const& context) -> CommandResult
                {
                    if (context.positionals.isEmpty())
                    {
                        return CommandResult::makeError("Usage: data history remove <index|all>");
                    }

                    auto historyService = MOSAIC_SERVICE(HistoryService);
                    if (historyService == nullptr)
                    {
                        return CommandResult::makeError("History service not available");
                    }

                    String arg = context.positionals[0];
                    if (arg == "all")
                    {
                        historyService->removeAll();
                        Console::writeLine("Cleared all history");
                        return CommandResult::makeSuccess();
                    }

                    auto indexOpt = StringUtilities::tryParseUInt64(arg);
                    if (!indexOpt.hasValue())
                    {
                        return CommandResult::makeError("Invalid index");
                    }

                    usize index = static_cast<usize>(indexOpt.getValue());
                    if (index >= historyService->getEntries().getCount())
                    {
                        return CommandResult::makeError("Invalid history index");
                    }

                    historyService->removeEntry(index);
                    Console::writeLine("Removed entry [" + StringUtilities::toString(static_cast<uint64>(index)) + "]");
                    return CommandResult::makeSuccess();
                });

        history
            .subcommand("clear", "Clear all history")
            .onInvoke(
                [](CommandContext const&) -> CommandResult
                {
                    auto historyService = MOSAIC_SERVICE(HistoryService);
                    if (historyService == nullptr)
                    {
                        return CommandResult::makeError("History service not available");
                    }

                    historyService->removeAll();
                    Console::writeLine("Cleared all history");
                    return CommandResult::makeSuccess();
                });
    }
}

