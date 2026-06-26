#include "Mosaic/Services/HistoryService.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/Storage/FileStream.hpp"
#include "Mosaic/Storage/Path.hpp"

#include <chrono>

#include <nlohmann/json.hpp>

namespace Mosaic
{
    bool HistoryEntry::operator==(HistoryEntry const& other) const
    {
        if (location.kind != other.location.kind)
        {
            return false;
        }

        switch (location.kind)
        {
            case Data::ResourceKind::File:
            {
                auto const& f1 = std::get<Data::FileLocation>(location.value);
                auto const& f2 = std::get<Data::FileLocation>(other.location.value);
                return f1.absolutePath == f2.absolutePath && 
                       decoderId == other.decoderId && 
                       documentViewId == other.documentViewId;
            }
            case Data::ResourceKind::Url:
            {
                auto const& u1 = std::get<Data::UrlLocation>(location.value);
                auto const& u2 = std::get<Data::UrlLocation>(other.location.value);
                return u1.url == u2.url && 
                       decoderId == other.decoderId && 
                       documentViewId == other.documentViewId;
            }
            case Data::ResourceKind::Archive:
            {
                auto const& a1 = std::get<Data::ArchiveLocation>(location.value);
                auto const& a2 = std::get<Data::ArchiveLocation>(other.location.value);
                return a1.baseResourceId == a2.baseResourceId &&
                       a1.entryPath == a2.entryPath &&
                       decoderId == other.decoderId &&
                       documentViewId == other.documentViewId;
            }
            case Data::ResourceKind::Disk:
            {
                auto const& d1 = std::get<Data::DiskLocation>(location.value);
                auto const& d2 = std::get<Data::DiskLocation>(other.location.value);
                return d1.partitionIndex == d2.partitionIndex &&
                       d1.partitionGuid == d2.partitionGuid &&
                       d1.volumeLabel == d2.volumeLabel &&
                       d1.fileSystemPath == d2.fileSystemPath &&
                       decoderId == other.decoderId &&
                       documentViewId == other.documentViewId;
            }
        }

        return false;
    }

    HistoryService::HistoryService()
    {
    }

    HistoryService::~HistoryService()
    {
        finalize();
    }

    bool HistoryService::initialize()
    {
        if (initialized)
        {
            return true;
        }

        auto settings = MOSAIC_SERVICE(SettingsService);
        if (settings != nullptr)
        {
            settings->registerSetting("data/historyEnabled", true);
            settings->registerSetting("data/historyMaxEntries", static_cast<int64>(maxEntries));
            maxEntries = static_cast<usize>(settings->get<int64>("data/historyMaxEntries"));
        }

        loadSession();

        initialized = true;
        return true;
    }

    void HistoryService::finalize()
    {
        if (!initialized)
        {
            return;
        }

        saveSession();
        recentEntries.removeAll();
        initialized = false;
    }

    void HistoryService::setMaximumEntries(usize value)
    {
        maxEntries = value;
        if (recentEntries.getCount() > maxEntries)
        {
            usize const excess = recentEntries.getCount() - maxEntries;
            recentEntries.removeRange(recentEntries.begin(), recentEntries.begin() + static_cast<ptrdiff_t>(excess));
        }

        if (auto settings = MOSAIC_SERVICE(SettingsService))
        {
            settings->set("data/historyMaxEntries", static_cast<int64>(maxEntries));
        }
    }

    usize HistoryService::getMaximumEntries() const
    {
        return maxEntries;
    }

    void HistoryService::addEntry(Data::ResourceLocation const& location, Optional<String> const& decoderId, Optional<String> const& documentViewId)
    {
        if (auto settings = MOSAIC_SERVICE(SettingsService))
        {
            if (!settings->get<bool>("data/historyEnabled"))
            {
                return;
            }
        }

        add(location, 
            decoderId.hasValue() ? decoderId.getValue() : String(),
            documentViewId.hasValue() ? documentViewId.getValue() : String());
    }

    void HistoryService::removeEntry(usize index)
    {
        if (index >= recentEntries.getCount())
        {
            return;
        }

        recentEntries.removeAt(recentEntries.begin() + static_cast<ptrdiff_t>(index));
        saveSession();
    }

    void HistoryService::removeAll()
    {
        recentEntries.removeAll();
        saveSession();
    }

    Vector<HistoryEntry> const& HistoryService::getEntries() const
    {
        return recentEntries;
    }

    Optional<HistoryEntry> HistoryService::getEntry(usize index) const
    {
        if (index >= recentEntries.getCount())
        {
            return nilOption;
        }

        return recentEntries[index];
    }

    void HistoryService::add(Data::ResourceLocation const& location, String const& decoderId, String const& documentViewId)
    {
        HistoryEntry newEntry;
        newEntry.location = location;
        newEntry.decoderId = decoderId;
        newEntry.documentViewId = documentViewId;
        newEntry.timestamp = getCurrentTimestamp();

        for (auto iter = recentEntries.begin(); iter != recentEntries.end(); ++iter)
        {
            if (*iter == newEntry)
            {
                recentEntries.removeAt(iter);
                break;
            }
        }

        recentEntries.append(std::move(newEntry));

        if (recentEntries.getCount() > maxEntries)
        {
            usize const excess = recentEntries.getCount() - maxEntries;
            recentEntries.removeRange(recentEntries.begin(), recentEntries.begin() + static_cast<ptrdiff_t>(excess));
        }

        saveSession();
    }

    int64 HistoryService::getCurrentTimestamp() const
    {
        auto now = std::chrono::system_clock::now();
        auto duration = now.time_since_epoch();
        return std::chrono::duration_cast<std::chrono::seconds>(duration).count();
    }

    String HistoryService::getSessionFilePath() const
    {
        auto systemService = MOSAIC_SERVICE(SystemService);
        auto settings = MOSAIC_SERVICE(SettingsService);

        if (systemService == nullptr || settings == nullptr)
        {
            return String();
        }

        String const appDir = systemService->getAppDataDirectory(settings->getAppName());
        if (appDir.isEmpty())
        {
            return String();
        }

        Path path = Path(appDir) / "session.json";
        return path.string();
    }

    void HistoryService::loadSession()
    {
        recentEntries.removeAll();

        String sessionPath = getSessionFilePath();
        if (sessionPath.isEmpty())
        {
            return;
        }

        FileStream fileStream;
        if (!fileStream.open(Path(sessionPath), FileMode::Read))
        {
            return;
        }

        int64 const length = fileStream.getLength();
        if (length <= 0)
        {
            return;
        }

        Vector<char> buffer;
        buffer.resize(static_cast<usize>(length));
        usize const bytesRead = fileStream.read(buffer.asMutablePointer(), static_cast<usize>(length));
        fileStream.close();

        if (bytesRead == 0)
        {
            return;
        }

        nlohmann::json root = nlohmann::json::parse(buffer.begin(), buffer.begin() + static_cast<ptrdiff_t>(bytesRead));

        if (!root.contains("history") || !root["history"].is_array())
        {
            return;
        }

        auto const& historyArray = root["history"];

        for (auto const& item : historyArray)
        {
            if (!item.contains("kind") || !item.at("kind").is_number())
            {
                continue;
            }

            HistoryEntry entry;
            entry.location.kind = static_cast<Data::ResourceKind>(item.at("kind").get<int>());

            if (item.contains("decoderId") && item.at("decoderId").is_string())
            {
                entry.decoderId = item.at("decoderId").get<String>();
            }

            if (item.contains("documentViewId") && item.at("documentViewId").is_string())
            {
                entry.documentViewId = item.at("documentViewId").get<String>();
            }

            if (item.contains("timestamp") && item.at("timestamp").is_number())
            {
                entry.timestamp = item.at("timestamp").get<int64>();
            }

            switch (entry.location.kind)
            {
                case Data::ResourceKind::File:
                {
                    if (item.contains("path") && item.at("path").is_string())
                    {
                        entry.location.value = Data::FileLocation{item.at("path").get<String>()};
                    }
                    else
                    {
                        continue;
                    }
                    break;
                }
                case Data::ResourceKind::Url:
                {
                    if (item.contains("url") && item.at("url").is_string())
                    {
                        entry.location.value = Data::UrlLocation{item.at("url").get<String>()};
                    }
                    else
                    {
                        continue;
                    }
                    break;
                }
                case Data::ResourceKind::Archive:
                {
                    if (item.contains("base") && item.at("base").is_number() &&
                        item.contains("entry") && item.at("entry").is_string())
                    {
                        entry.location.value = Data::ArchiveLocation{
                            item.at("base").get<uint64>(),
                            item.at("entry").get<String>()};
                    }
                    else
                    {
                        continue;
                    }
                    break;
                }
                case Data::ResourceKind::Disk:
                {
                    Data::DiskLocation diskLoc;
                    if (item.contains("partitionIndex") && item.at("partitionIndex").is_number())
                    {
                        diskLoc.partitionIndex = item.at("partitionIndex").get<int64>();
                    }
                    if (item.contains("partitionGuid") && item.at("partitionGuid").is_string())
                    {
                        diskLoc.partitionGuid = item.at("partitionGuid").get<String>();
                    }
                    if (item.contains("volumeLabel") && item.at("volumeLabel").is_string())
                    {
                        diskLoc.volumeLabel = item.at("volumeLabel").get<String>();
                    }
                    if (item.contains("fileSystemPath") && item.at("fileSystemPath").is_string())
                    {
                        diskLoc.fileSystemPath = item.at("fileSystemPath").get<String>();
                    }
                    entry.location.value = diskLoc;
                    break;
                }
            }

            recentEntries.append(std::move(entry));
        }
    }

    void HistoryService::saveSession()
    {
        String sessionPath = getSessionFilePath();
        if (sessionPath.isEmpty())
        {
            return;
        }

        nlohmann::json root;

        FileStream inStream;
        if (inStream.open(Path(sessionPath), FileMode::Read))
        {
            int64 const length = inStream.getLength();
            if (length > 0)
            {
                Vector<char> buffer;
                buffer.resize(static_cast<usize>(length));
                usize const bytesRead = inStream.read(buffer.asMutablePointer(), static_cast<usize>(length));

                if (bytesRead > 0)
                {
                    root = nlohmann::json::parse(buffer.begin(), buffer.begin() + static_cast<ptrdiff_t>(bytesRead));
                }
            }
            inStream.close();
        }

        nlohmann::json array = nlohmann::json::array();

        for (auto const& entry : recentEntries)
        {
            nlohmann::json item;
            item["kind"] = static_cast<int>(entry.location.kind);

            if (!entry.decoderId.isEmpty())
            {
                item["decoderId"] = entry.decoderId;
            }

            if (!entry.documentViewId.isEmpty())
            {
                item["documentViewId"] = entry.documentViewId;
            }

            if (entry.timestamp > 0)
            {
                item["timestamp"] = entry.timestamp;
            }

            switch (entry.location.kind)
            {
                case Data::ResourceKind::File:
                {
                    auto const& f = std::get<Data::FileLocation>(entry.location.value);
                    item["path"] = f.absolutePath;
                    break;
                }
                case Data::ResourceKind::Url:
                {
                    auto const& u = std::get<Data::UrlLocation>(entry.location.value);
                    item["url"] = u.url;
                    break;
                }
                case Data::ResourceKind::Archive:
                {
                    auto const& a = std::get<Data::ArchiveLocation>(entry.location.value);
                    item["base"] = a.baseResourceId;
                    item["entry"] = a.entryPath;
                    break;
                }
                case Data::ResourceKind::Disk:
                {
                    auto const& d = std::get<Data::DiskLocation>(entry.location.value);
                    item["partitionIndex"] = d.partitionIndex;
                    item["partitionGuid"] = d.partitionGuid;
                    item["volumeLabel"] = d.volumeLabel;
                    item["fileSystemPath"] = d.fileSystemPath;
                    break;
                }
            }

            array.push_back(item);
        }

        root["history"] = array;

        String const jsonStr = root.dump(2);

        FileStream outStream;
        if (outStream.open(Path(sessionPath), FileMode::Write))
        {
            outStream.write(jsonStr.asPointer(), jsonStr.getCount());
            outStream.close();
        }
    }
}
