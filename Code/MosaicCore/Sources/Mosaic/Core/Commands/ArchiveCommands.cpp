#include "ArchiveCommands.hpp"

#include "Mosaic/Core/StringBuilder.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Data/ArchiveDecoder.hpp"
#include "Mosaic/Data/DataService.hpp"
#include "Mosaic/Services/ConsoleService.hpp"
#include "Mosaic/Services/ConsoleWriter.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Storage/FileStream.hpp"
#include "Mosaic/Storage/FileUtilities.hpp"

namespace Mosaic
{
    using Console::CommandContext;
    using Console::CommandResult;

    static String formatDate(std::chrono::system_clock::time_point const& tp)
    {
        if (tp.time_since_epoch().count() == 0)
        {
            return String("----------");
        }
        std::time_t t = std::chrono::system_clock::to_time_t(tp);
        std::tm localTm{};
#if defined(_WIN32)
        localtime_s(&localTm, &t);
#else
        localtime_r(&t, &localTm);
#endif
        char buf[16];
        std::snprintf(buf, sizeof(buf), "%02d-%02d-%04d", localTm.tm_mon + 1, localTm.tm_mday, localTm.tm_year + 1900);
        return String(buf);
    }

    static String formatTime(std::chrono::system_clock::time_point const& tp)
    {
        if (tp.time_since_epoch().count() == 0)
        {
            return String("-----");
        }
        std::time_t t = std::chrono::system_clock::to_time_t(tp);
        std::tm localTm{};
#if defined(_WIN32)
        localtime_s(&localTm, &t);
#else
        localtime_r(&t, &localTm);
#endif
        char buf[16];
        std::snprintf(buf, sizeof(buf), "%02d:%02d", localTm.tm_hour, localTm.tm_min);
        return String(buf);
    }

    void registerArchiveCommands(Console::ConsoleCommandBuilder& data)
    {
        auto archive = data.subcommand("archive", "Archive tools");

        archive
            .subcommand("info", "Show archive information")
            .arg("id", "Archive resource id", true)
            .onInvoke(
                [&](CommandContext const& context) -> CommandResult
                {
                    auto& dataService = getService<Data::DataService>();

                    if (context.positionals.isEmpty())
                    {
                        return CommandResult::makeError("Usage: data archive info <id>");
                    }
                    auto idOpt = StringUtilities::tryParseUInt64(context.positionals[0]);

                    if (!idOpt.hasValue())
                    {
                        return CommandResult::makeError("Invalid id");
                    }
                    auto decoderOpt = dataService.getResourceDecoder(*idOpt);

                    if (!decoderOpt.hasValue() || decoderOpt.getValue() == nullptr)
                    {
                        return CommandResult::makeError("Resource not found");
                    }
                    auto const* arch = dynamic_cast<ArchiveDecoder const*>(decoderOpt.getValue());

                    if (arch == nullptr)
                    {
                        return CommandResult::makeError("Resource is not an archive");
                    }
                    auto const* archiveData = arch->getArchive();
                    Vector<Data::ArchiveEntry> entries = archiveData ? archiveData->entries : Vector<Data::ArchiveEntry>{};
                    uint64 totalUnc = 0;
                    uint64 totalCmp = 0;
                    for (auto const& e : entries)
                    {
                        if (!e.isDirectory)
                        {
                            totalUnc += e.size;
                            totalCmp += e.compressedSize;
                        }
                    }
                    StringBuilder out;
                    out.appendFormat("Entries: {}\n", entries.getCount());
                    out.appendFormat("Total size: {} bytes\n", totalUnc);
                    out.appendFormat("Total compressed: {} bytes\n", totalCmp);
                    return CommandResult::makeSuccess(out.takeString());
                });

        archive
            .subcommand("list", "List entries in an archive resource")
            .arg("id", "Archive resource id", true)
            .onInvoke(
                [&](CommandContext const& context) -> CommandResult
                {
                    auto& dataService = getService<Data::DataService>();

                    if (context.positionals.isEmpty())
                    {
                        return CommandResult::makeError("Usage: data archive list <id>");
                    }

                    auto idOpt = StringUtilities::tryParseUInt64(context.positionals[0]);

                    if (!idOpt.hasValue())
                    {
                        return CommandResult::makeError("Invalid id");
                    }

                    auto decoderOpt = dataService.getResourceDecoder(*idOpt);

                    if (!decoderOpt.hasValue() || decoderOpt.getValue() == nullptr)
                    {
                        return CommandResult::makeError("Resource not found");
                    }

                    auto const* arch = dynamic_cast<ArchiveDecoder const*>(decoderOpt.getValue());

                    if (arch == nullptr)
                    {
                        return CommandResult::makeError("Resource is not an archive");
                    }

                    auto const* archiveData = arch->getArchive();
                    Vector<Data::ArchiveEntry> entries = archiveData ? archiveData->entries : Vector<Data::ArchiveEntry>{};

                    Console::writeLine("  Length      Date    Time    Name");
                    Console::writeLine("---------  ---------- -----   ----");
                    uint64 totalLen = 0;
                    uint64 fileCount = 0;
                    for (auto const& e : entries)
                    {
                        if (e.isDirectory)
                        {
                            continue;
                        }
                        totalLen += e.size;
                        ++fileCount;
                        String len = StringUtilities::toString(static_cast<uint64>(e.size));
                        String date = formatDate(e.modifiedTime);
                        String time = formatTime(e.modifiedTime);
                        StringBuilder line;
                        if (len.getCount() < 9)
                        {
                            line.append(String(9 - len.getCount(), ' '));
                        }
                        line.append(len);
                        line.append("  ");
                        line.append(date);
                        line.append(" ");
                        line.append(time);
                        line.append("   ");
                        line.append(e.path);
                        Console::writeLine(line.takeString());
                    }
                    Console::writeLine("---------                     -------");
                    StringBuilder sum;
                    String tlen = StringUtilities::toString(totalLen);

                    if (tlen.getCount() < 9)
                    {
                        sum.append(String(9 - tlen.getCount(), ' '));
                    }
                    sum.append(tlen);
                    sum.append("                     ");
                    sum.append(StringUtilities::toString(fileCount));
                    sum.append(" files");
                    Console::writeLine(sum.takeString());
                    return CommandResult::makeSuccess();
                });

        archive
            .subcommand("list-details", "List entries with details")
            .arg("id", "Archive resource id", true)
            .onInvoke(
                [&](CommandContext const& context) -> CommandResult
                {
                    auto& dataService = getService<Data::DataService>();

                    if (context.positionals.isEmpty())
                    {
                        return CommandResult::makeError("Usage: data archive list-details <id>");
                    }
                    auto idOpt = StringUtilities::tryParseUInt64(context.positionals[0]);

                    if (!idOpt.hasValue())
                    {
                        return CommandResult::makeError("Invalid id");
                    }
                    auto decoderOpt = dataService.getResourceDecoder(*idOpt);

                    if (!decoderOpt.hasValue() || decoderOpt.getValue() == nullptr)
                    {
                        return CommandResult::makeError("Resource not found");
                    }
                    auto const* arch = dynamic_cast<ArchiveDecoder const*>(decoderOpt.getValue());

                    if (arch == nullptr)
                    {
                        return CommandResult::makeError("Resource is not an archive");
                    }
                    auto const* archiveData = arch->getArchive();
                    Vector<Data::ArchiveEntry> entries = archiveData ? archiveData->entries : Vector<Data::ArchiveEntry>{};
                    Console::writeLine(" Length   Method    Size  Cmpr    Date    Time   CRC-32   Name");
                    Console::writeLine("--------  ------  ------- ---- ---------- ----- --------  ----");
                    uint64 totalLen = 0;
                    uint64 totalCmp = 0;
                    uint64 fileCount = 0;
                    for (auto const& e : entries)
                    {
                        if (e.isDirectory)
                        {
                            continue;
                        }
                        ++fileCount;
                        totalLen += e.size;
                        totalCmp += e.compressedSize;
                        String method = (e.compressedSize < e.size) ? String("Defl:N") : String("Store");
                        int cmpr = (e.size > 0) ? static_cast<int>((100 * (e.size - e.compressedSize)) / e.size) : 0;
                        StringBuilder line;
                        String len = StringUtilities::toString(static_cast<uint64>(e.size));
                        if (len.getCount() < 8)
                        {
                            line.append(String(8 - len.getCount(), ' '));
                        }
                        line.append(len);
                        line.append("  ");
                        if (method.getCount() < 6)
                        {
                            line.append(String(6 - method.getCount(), ' '));
                        }
                        line.append(method);
                        line.append("  ");
                        String cmp = StringUtilities::toString(static_cast<uint64>(e.compressedSize));
                        if (cmp.getCount() < 7)
                        {
                            line.append(String(7 - cmp.getCount(), ' '));
                        }
                        line.append(cmp);
                        line.append(" ");
                        char pbuf[5];
                        std::snprintf(pbuf, sizeof(pbuf), "%3d%%", cmpr);
                        line.append(String(pbuf));
                        line.append(" ");
                        line.append(formatDate(e.modifiedTime));
                        line.append(" ");
                        line.append(formatTime(e.modifiedTime));
                        line.append(" ");
                        char crcbuf[9];
                        std::snprintf(crcbuf, sizeof(crcbuf), "%08x", static_cast<unsigned int>(e.crc32));
                        line.append(String(crcbuf));
                        line.append("  ");
                        line.append(e.path);
                        Console::writeLine(line.takeString());
                    }
                    Console::writeLine("--------  ------  ------- ---- ---------- ----- --------  -------");
                    int cmprTotal = (totalLen > 0) ? static_cast<int>((100 * (totalLen - totalCmp)) / totalLen) : 0;
                    StringBuilder sum;
                    String tlen = StringUtilities::toString(totalLen);

                    if (tlen.getCount() < 8)
                    {
                        sum.append(String(8 - tlen.getCount(), ' '));
                    }
                    sum.append(tlen);
                    sum.append("  ");
                    sum.append("      ");
                    sum.append("  ");
                    String tcmp = StringUtilities::toString(totalCmp);

                    if (tcmp.getCount() < 7)
                    {
                        sum.append(String(7 - tcmp.getCount(), ' '));
                    }
                    sum.append(tcmp);
                    sum.append("  ");
                    char pbuf2[5];
                    std::snprintf(pbuf2, sizeof(pbuf2), "%3d%%", cmprTotal);
                    sum.append(String(pbuf2));
                    sum.append("  ");
                    sum.append("          ");
                    sum.append(" ");
                    sum.append("     ");
                    sum.append(" ");
                    sum.append("--------");
                    sum.append("  ");
                    sum.append(StringUtilities::toString(fileCount));
                    sum.append(" files");
                    Console::writeLine(sum.takeString());
                    return CommandResult::makeSuccess();
                });

        archive
            .subcommand("test", "Test all entries by reading them")
            .arg("id", "Archive resource id", true)
            .onInvoke(
                [&](CommandContext const& context) -> CommandResult
                {
                    auto& dataService = getService<Data::DataService>();

                    if (context.positionals.isEmpty())
                    {
                        return CommandResult::makeError("Usage: data archive test <id>");
                    }
                    auto idOpt = StringUtilities::tryParseUInt64(context.positionals[0]);

                    if (!idOpt.hasValue())
                    {
                        return CommandResult::makeError("Invalid id");
                    }
                    auto decoderOpt = dataService.getResourceDecoder(*idOpt);

                    if (!decoderOpt.hasValue() || decoderOpt.getValue() == nullptr)
                    {
                        return CommandResult::makeError("Resource not found");
                    }
                    auto const* arch = dynamic_cast<ArchiveDecoder const*>(decoderOpt.getValue());

                    if (arch == nullptr)
                    {
                        return CommandResult::makeError("Resource is not an archive");
                    }
                    auto const* archiveData = arch->getArchive();
                    Vector<Data::ArchiveEntry> entries = archiveData ? archiveData->entries : Vector<Data::ArchiveEntry>{};
                    usize failures = 0;
                    Vector<uint8> buf;
                    buf.resize(static_cast<usize>(64) * static_cast<usize>(1024));
                    for (auto const& e : entries)
                    {
                        if (e.isDirectory)
                        {
                            continue;
                        }
                        auto ds = arch->getEntry(e.path);
                        if (!ds.stream)
                        {
                            ++failures;
                            continue;
                        }
                        uint64 readTotal = 0;
                        for (;;)
                        {
                            usize n = ds.stream->read(buf.asMutablePointer(), buf.getCount());
                            if (n == 0)
                            {
                                break;
                            }
                            readTotal += n;
                        }
                        if (e.size > 0 && readTotal != e.size)
                        {
                            ++failures;
                        }
                    }
                    return (failures == 0) ? CommandResult::makeSuccess("OK") : CommandResult::makeError(StringUtilities::toString(static_cast<uint64>(failures)) + " failed");
                });

        archive
            .subcommand("extract", "Extract a single entry to a directory")
            .arg("id", "Archive resource id", true)
            .arg("entry", "Entry path", true)
            .arg("dir", "Output directory", true)
            .onInvoke(
                [&](CommandContext const& context) -> CommandResult
                {
                    auto& dataService = getService<Data::DataService>();

                    if (context.positionals.getCount() < 3)
                    {
                        return CommandResult::makeError("Usage: data archive extract <id> <entry> <out>");
                    }

                    auto idOpt = StringUtilities::tryParseUInt64(context.positionals[0]);

                    if (!idOpt.hasValue())
                    {
                        return CommandResult::makeError("Invalid id");
                    }

                    String entry = context.positionals[1];
                    String outDir = context.positionals[2];

                    auto decoderOpt = dataService.getResourceDecoder(*idOpt);

                    if (!decoderOpt.hasValue() || decoderOpt.getValue() == nullptr)
                    {
                        return CommandResult::makeError("Resource not found");
                    }

                    auto const* arch = dynamic_cast<ArchiveDecoder const*>(decoderOpt.getValue());

                    if (arch == nullptr)
                    {
                        return CommandResult::makeError("Resource is not an archive");
                    }

                    auto ds = arch->getEntry(entry);

                    if (!ds.stream)
                    {
                        return CommandResult::makeError("Failed to read entry");
                    }
                    Path outPath = Path(outDir) / Path(entry);
                    FileUtilities::createDirectories(outPath.parentPath());
                    Vector<uint8> buf;
                    buf.resize(static_cast<usize>(64) * static_cast<usize>(1024));
                    auto outFs = FileStream::make(outPath, FileMode::Truncate);

                    if (!outFs.isOpened())
                    {
                        return CommandResult::makeError("Failed to open output");
                    }
                    for (;;)
                    {
                        usize n = ds.stream->read(buf.asMutablePointer(), buf.getCount());
                        if (n == 0)
                        {
                            break;
                        }
                        if (outFs.write(buf.asPointer(), n) != n)
                        {
                            return CommandResult::makeError("Failed to write output");
                        }
                    }
                    outFs.flush();
                    return CommandResult::makeSuccess(String("Wrote ") + outPath.string());
                });

        archive
            .subcommand("extract-all", "Extract all entries to a directory")
            .arg("id", "Archive resource id", true)
            .arg("dir", "Output directory", true)
            .onInvoke(
                [&](CommandContext const& context) -> CommandResult
                {
                    auto& dataService = getService<Data::DataService>();

                    if (context.positionals.getCount() < 2)
                    {
                        return CommandResult::makeError("Usage: data archive extract-all <id> <outDir>");
                    }

                    auto idOpt = StringUtilities::tryParseUInt64(context.positionals[0]);

                    if (!idOpt.hasValue())
                    {
                        return CommandResult::makeError("Invalid id");
                    }
                    String outDir = context.positionals[1];

                    auto decoderOpt = dataService.getResourceDecoder(*idOpt);

                    if (!decoderOpt.hasValue() || decoderOpt.getValue() == nullptr)
                    {
                        return CommandResult::makeError("Resource not found");
                    }
                    auto const* arch = dynamic_cast<ArchiveDecoder const*>(decoderOpt.getValue());

                    if (arch == nullptr)
                    {
                        return CommandResult::makeError("Resource is not an archive");
                    }

                    auto const* archiveData = arch->getArchive();
                    Vector<Data::ArchiveEntry> entries = archiveData ? archiveData->entries : Vector<Data::ArchiveEntry>{};
                    Vector<uint8> buf;
                    buf.resize(static_cast<usize>(64) * static_cast<usize>(1024));
                    for (auto const& e : entries)
                    {
                        if (e.isDirectory)
                        {
                            continue;
                        }
                        auto ds = arch->getEntry(e.path);
                        if (!ds.stream)
                        {
                            return CommandResult::makeError(String("Failed to read entry: ") + e.path);
                        }
                        Path dest = Path(outDir) / Path(e.path);
                        FileUtilities::createDirectories(dest.parentPath());
                        auto outFs = FileStream::make(dest, FileMode::Truncate);
                        if (!outFs.isOpened())
                        {
                            return CommandResult::makeError(String("Failed to open: ") + dest.string());
                        }
                        for (;;)
                        {
                            usize n = ds.stream->read(buf.asMutablePointer(), buf.getCount());
                            if (n == 0)
                            {
                                break;
                            }
                            if (outFs.write(buf.asPointer(), n) != n)
                            {
                                return CommandResult::makeError(String("Failed to write: ") + dest.string());
                            }
                        }
                        outFs.flush();
                    }
                    return CommandResult::makeSuccess("OK");
                });
    }
}
