#include "ClipboardService.hpp"

#include "Mosaic/Core/DirectoryUtilities.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Storage/FileUtilities.hpp"
#include "Mosaic/Storage/Path.hpp"
#include <nlohmann/json.hpp>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <thread>

namespace Mosaic
{
    static uint64 nowMillis()
    {
        return static_cast<uint64>(std::chrono::duration_cast<std::chrono::milliseconds>(
                                       std::chrono::steady_clock::now().time_since_epoch())
                                       .count());
    }

    bool ClipboardService::initialize()
    {
        storageDir = DirectoryUtilities::getAppDataSubdirectory("Mosaic.Tool.Clipboard", "Mosaic");
        imagesDir = storageDir + "/images";
        jsonPath = storageDir + "/clipboard.json";

        ensureDirectory(storageDir);
        ensureDirectory(imagesDir);

        loadFromDisk();

        monitoringEnabled = ExtensionSettings::get<bool>("enabled");
        maxItems = static_cast<size_t>(ExtensionSettings::get<int>("maxItems"));
        stopRequested = false;
        monitorThread = std::thread(&ClipboardService::runMonitorLoop, this);
        return true;
    }

    void ClipboardService::finalize()
    {
        stopRequested = true;
        if (monitorThread.joinable())
        {
            monitorThread.join();
        }
    }

    void ClipboardService::setMonitoringEnabled(bool enabled)
    {
        monitoringEnabled.store(enabled, std::memory_order_relaxed);
        ExtensionSettings::set("enabled", enabled);
    }

    bool ClipboardService::isMonitoringEnabled() const
    {
        return monitoringEnabled;
    }

    void ClipboardService::clearHistory()
    {
        std::lock_guard<std::mutex> lock(mutex);
        history.removeAll();
        saveToDisk();
        if (changedCallback)
        {
            changedCallback(history);
        }
    }

    void ClipboardService::setMaxItems(size_t maxItems_)
    {
        maxItems = maxItems_;
        ExtensionSettings::set("maxItems", static_cast<int>(maxItems));
        if (history.getCount() > maxItems)
        {
            history.resize(maxItems);
            if (changedCallback)
            {
                changedCallback(history);
            }
        }
    }

    Vector<ClipboardItem> const& ClipboardService::getHistory() const
    {
        return history;
    }

    Vector<ClipboardItem> ClipboardService::getHistorySnapshot() const
    {
        std::lock_guard<std::mutex> lock(mutex);
        return history;
    }

    void ClipboardService::setChangedCallback(ClipboardChangedCallback cb)
    {
        changedCallback = std::move(cb);
    }

    void ClipboardService::copyText(String const& text)
    {
        if (auto* system = MOSAIC_SERVICE(SystemService))
        {
            if (system->copyToClipboard(text))
            {
                lastClipboardText = text;
                ClipboardItem item{.kind = ClipboardItemKind::Text, .text = text, .timestampMs = nowMillis()};
                {
                    std::lock_guard<std::mutex> lock(mutex);
                    // Remove existing identical item so it re-inserts as newest
                    for (auto it = history.begin(); it != history.end(); ++it)
                    {
                        if (it->kind == ClipboardItemKind::Text && it->text == text)
                        {
                            history.removeAt(it);
                            break;
                        }
                    }
                    history.insert(history.begin(), std::move(item));

                    if (history.getCount() > maxItems)
                    {
                        history.resize(maxItems);
                    }
                }
                if (changedCallback)
                {
                    changedCallback(history);
                }
                saveToDisk();
            }
        }
    }

    void ClipboardService::copyFiles(Vector<String> const& paths)
    {
        if (paths.isEmpty())
        {
            return;
        }

        if (auto* system = MOSAIC_SERVICE(SystemService))
        {
            if (system->copyFilesToClipboard(paths))
            {
                ClipboardItem item;
                item.kind = ClipboardItemKind::Files;
                item.filePaths = paths;
                item.timestampMs = nowMillis();
                {
                    std::lock_guard<std::mutex> lock(mutex);

                    for (auto it = history.begin(); it != history.end(); ++it)
                    {
                        if (it->kind == ClipboardItemKind::Files && it->filePaths.stdVector() == paths.stdVector())
                        {
                            history.removeAt(it);
                            break;
                        }
                    }
                    history.insert(history.begin(), std::move(item));

                    if (history.getCount() > maxItems)
                    {
                        history.resize(maxItems);
                    }
                }
                if (changedCallback)
                {
                    changedCallback(history);
                }
                saveToDisk();
            }
        }
    }

    void ClipboardService::copyImage(Vector<uint8> const& pngBytes)
    {
        if (pngBytes.isEmpty())
        {
            return;
        }

        if (auto* system = MOSAIC_SERVICE(SystemService))
        {
            if (system->copyImageToClipboard(pngBytes))
            {
                // Set a self marker so the monitor loop can recognize this as our own change
                system->setClipboardSelfMarker("MosaicSelf");
                // Promote existing identical image item to front instead of duplicating
                std::lock_guard<std::mutex> lock(mutex);
                // Compute simple hash (FNV used elsewhere)
                uint64_t h = 1469598103934665603ull;
                for (uint8 b : pngBytes)
                {
                    h ^= (uint64_t)b;
                    h *= 1099511628211ull;
                }
                String hstr = StringUtilities::toString(h);
                lastClipboardImageHash = hstr;

                for (auto it = history.begin(); it != history.end(); ++it)
                {
                    if (it->kind == ClipboardItemKind::Image)
                    {
                        uint64_t hi = 1469598103934665603ull;
                        for (uint8 b : it->imagePng)
                        {
                            hi ^= (uint64_t)b;
                            hi *= 1099511628211ull;
                        }

                        if (StringUtilities::toString(hi) == hstr)
                        {
                            ClipboardItem moved = std::move(*it);
                            history.removeAt(it);
                            moved.timestampMs = nowMillis();
                            history.insert(history.begin(), std::move(moved));

                            if (changedCallback)
                            {
                                changedCallback(history);
                            }
                            saveToDisk();
                            return;
                        }
                    }
                }

                ClipboardItem item;
                item.kind = ClipboardItemKind::Image;
                item.imagePng = pngBytes;
                item.timestampMs = nowMillis();
                history.insert(history.begin(), std::move(item));
                if (history.getCount() > maxItems)
                {
                    history.resize(maxItems);
                }
                if (changedCallback)
                {
                    changedCallback(history);
                }
                saveToDisk();
            }
        }
    }

    void ClipboardService::removeItemAt(size_t index)
    {
        {
            std::lock_guard<std::mutex> lock(mutex);
            if (index >= history.getCount())
            {
                return;
            }
            history.removeAt(history.begin() + static_cast<long>(index));
        }
        saveToDisk();
        if (changedCallback)
        {
            changedCallback(history);
        }
    }

    void ClipboardService::poll()
    {
        // No-op: background thread monitors clipboard
    }

    void ClipboardService::runMonitorLoop()
    {
        using namespace std::chrono_literals;
        uint64_t lastSeq = 0;
        if (auto* system = MOSAIC_SERVICE(SystemService))
        {
            lastSeq = system->getClipboardSequenceNumber();
        }
        while (!stopRequested.load(std::memory_order_relaxed))
        {
            if (monitoringEnabled.load(std::memory_order_relaxed))
            {
                if (auto* system = MOSAIC_SERVICE(SystemService))
                {
                    uint64_t const seq = system->getClipboardSequenceNumber();
                    bool changedSeq = (seq != 0 && seq != lastSeq);

                    if (changedSeq)
                    {
                        lastSeq = seq;
                    }

                    if (changedSeq)
                    {
                        // Determine kind: files > image > text
                        ClipboardItem item;
                        item.timestampMs = nowMillis();
                        if (system)
                        {
                            auto app = system->getLikelyClipboardSourceApp();
                            item.sourceAppId = app.id;
                            item.sourceAppName = app.name;
                            item.sourceAppIconPng = std::move(app.iconPng);
                        }

                        if (system->hasClipboardFiles())
                        {
                            item.kind = ClipboardItemKind::Files;
                            item.filePaths = system->getClipboardFiles();
                            item.text.removeAll();
                        }
                        else if (system->hasClipboardImage())
                        {
                            item.kind = ClipboardItemKind::Image;
                            item.text.removeAll();
                            item.imagePng = system->getClipboardImagePNG();
                            // If we see our self marker, promote existing entry and skip insert
                            String marker = system->getClipboardSelfMarker();

                            if (marker == "MosaicSelf")
                            {
                                for (auto it = history.begin(); it != history.end(); ++it)
                                {
                                    if (it->kind == ClipboardItemKind::Image)
                                    {
                                        // Promote first image; content hash compare is still fine as fallback
                                        ClipboardItem moved = std::move(*it);
                                        history.removeAt(it);
                                        moved.timestampMs = item.timestampMs;
                                        history.insert(history.begin(), std::move(moved));
                                        if (changedCallback)
                                        {
                                            changedCallback(history);
                                        }
                                        saveToDisk();
                                        goto next_loop;
                                    }
                                }
                            }
                            // Detect echo from our own copyImage and move existing item instead of duplicating
                            uint64_t hi = 1469598103934665603ull;
                            for (uint8 b : item.imagePng)
                            {
                                hi ^= (uint64_t)b;
                                hi *= 1099511628211ull;
                            }
                            String hstr = StringUtilities::toString(hi);

                            if (!lastClipboardImageHash.isEmpty() && hstr == lastClipboardImageHash)
                            {
                                for (auto it = history.begin(); it != history.end(); ++it)
                                {
                                    if (it->kind == ClipboardItemKind::Image)
                                    {
                                        uint64_t hj = 1469598103934665603ull;
                                        for (uint8 b : it->imagePng)
                                        {
                                            hj ^= (uint64_t)b;
                                            hj *= 1099511628211ull;
                                        }
                                        if (StringUtilities::toString(hj) == hstr)
                                        {
                                            ClipboardItem moved = std::move(*it);
                                            history.removeAt(it);
                                            moved.timestampMs = item.timestampMs;
                                            history.insert(history.begin(), std::move(moved));
                                            changedCallback(history);
                                            saveToDisk();
                                            goto next_loop;
                                        }
                                    }
                                }
                            }
                        }
                        else
                        {
                            String const txt = system->getClipboardText();

                            if (txt.isEmpty() || txt == lastClipboardText)
                            {
                                // No text or no change; continue
                                item.kind = ClipboardItemKind::Text; // but skip insert below
                                item.text = txt;
                            }
                            else
                            {
                                // Classify text as Link, Email, Color, or plain Text
                                item.text = txt;
                                auto isLink = [](String const& s) -> bool
                                {
                                    return s.findLast("http://", 0) == 0 ||
                                           s.findLast("https://", 0) == 0;
                                };
                                auto isEmail = [](String const& s) -> bool
                                {
                                    size_t at = s.findFirstOf('@');
                                    size_t dot = s.findFirstOf('.', at == String::noPosition ? 0 : at);
                                    return at != String::noPosition && dot != String::noPosition && at > 0 && dot > at + 1;
                                };
                                auto parseColor = [](String const& s, uint32_t& rgbaOut) -> bool
                                {
                                    // Accept #RRGGBB or #RRGGBBAA
                                    if (s.getCount() == 7 && s[0] == '#')
                                    {
                                        unsigned r, g, b;
                                        if (sscanf(s.asPointer() + 1, "%02x%02x%02x", &r, &g, &b) == 3)
                                        {
                                            rgbaOut = (uint32_t)((r << 24) | (g << 16) | (b << 8) | 0xFF);
                                            return true;
                                        }
                                    }
                                    else if (s.getCount() == 9 && s[0] == '#')
                                    {
                                        unsigned r, g, b, a;
                                        if (sscanf(s.asPointer() + 1, "%02x%02x%02x%02x", &r, &g, &b, &a) == 4)
                                        {
                                            rgbaOut = (uint32_t)((r << 24) | (g << 16) | (b << 8) | a);
                                            return true;
                                        }
                                    }
                                    return false;
                                };

                                uint32_t rgba = 0;
                                if (isLink(txt))
                                {
                                    item.kind = ClipboardItemKind::Link;
                                }
                                else if (isEmail(txt))
                                {
                                    item.kind = ClipboardItemKind::Email;
                                }
                                else if (parseColor(txt, rgba))
                                {
                                    item.kind = ClipboardItemKind::Color;
                                    item.colorRGBA = rgba;
                                }
                                else
                                {
                                    item.kind = ClipboardItemKind::Text;
                                }
                                lastClipboardText = txt;
                            }
                        }
                        bool changed = false;
                        {
                            std::lock_guard<std::mutex> lock(mutex);

                            if (history.isEmpty() ||
                                history.front().kind != item.kind ||
                                (item.kind == ClipboardItemKind::Text && history.front().text != item.text) ||
                                (item.kind == ClipboardItemKind::Files && history.front().filePaths.stdVector() != item.filePaths.stdVector()))
                            {
                                history.insert(history.begin(), std::move(item));
                                if (history.getCount() > maxItems)
                                {
                                    history.resize(maxItems);
                                }
                                changed = true;
                            }
                        }

                        if (changed && changedCallback)
                        {
                            changedCallback(history);
                            saveToDisk();
                        }
                    }
                next_loop:;
                }
            }
            std::this_thread::sleep_for(200ms);
        }
    }

    // --- Persistence ---

    bool ClipboardService::ensureDirectory(String const& path) const
    {
        return FileUtilities::createDirectories(Path(path));
    }

    bool ClipboardService::writeBinaryFile(String const& path, Vector<uint8> const& data) const
    {
        return FileUtilities::writeBytesToFile(Path(path), data);
    }

    bool ClipboardService::readBinaryFile(String const& path, Vector<uint8>& out) const
    {
        Mosaic::Vector<uint8> tmp;
        if (!FileUtilities::readFileToBytes(Path(path), tmp))
        {
            return false;
        }
        out.replaceAll(tmp.begin(), tmp.end());
        return true;
    }

    String ClipboardService::toHexSHA1(Vector<uint8> const& data)
    {
        // Reuse FNV as stable fallback if SHA1 not wired here
        uint64_t h = 1469598103934665603ull;
        for (uint8 b : data)
        {
            h ^= (uint64_t)b;
            h *= 1099511628211ull;
        }
        std::ostringstream oss;
        oss << std::hex << h;
        return oss.str();
    }

    bool ClipboardService::loadFromDisk()
    {
        if (!FileUtilities::exists(Path(jsonPath)))
            return true;
        try
        {
            std::ifstream in(jsonPath.stdString());
            if (!in.is_open())
            {
                return false;
            }
            nlohmann::json j;
            in >> j;
            Vector<ClipboardItem> loaded;
            if (j.contains("items") && j["items"].is_array())
            {
                for (auto& it : j["items"])
                {
                    ClipboardItem ci;
                    ci.timestampMs = it.value("timestampMs", 0ull);
                    String kind = it.value("kind", String("Text"));

                    if (kind == "Text")
                        ci.kind = ClipboardItemKind::Text;
                    else if (kind == "Link")
                        ci.kind = ClipboardItemKind::Link;
                    else if (kind == "Email")
                        ci.kind = ClipboardItemKind::Email;
                    else if (kind == "Color")
                        ci.kind = ClipboardItemKind::Color;
                    else if (kind == "Image")
                        ci.kind = ClipboardItemKind::Image;
                    else if (kind == "Files")
                        ci.kind = ClipboardItemKind::Files;
                    ci.text = it.value("text", String());
                    ci.sourceAppId = it.value("sourceAppId", String());
                    ci.sourceAppName = it.value("sourceAppName", String());

                    if (it.contains("sourceAppIcon") && it["sourceAppIcon"].is_string())
                    {
                        String iconPath = storageDir + "/" + it["sourceAppIcon"].get<String>();
                        readBinaryFile(iconPath, ci.sourceAppIconPng);
                    }

                    if (ci.kind == ClipboardItemKind::Files && it.contains("files"))
                    {
                        ci.filePaths = it["files"].get<Vector<String>>();
                    }
                    else if (ci.kind == ClipboardItemKind::Image && it.contains("image"))
                    {
                        String rel = it["image"].value("file", String());
                        if (!rel.isEmpty())
                        {
                            readBinaryFile(storageDir + "/" + rel, ci.imagePng);
                        }
                    }
                    else if (ci.kind == ClipboardItemKind::Color)
                    {
                        ci.colorRGBA = it.value("colorRGBA", 0u);
                    }
                    loaded.append(std::move(ci));
                }
            }
            {
                std::lock_guard<std::mutex> lock(mutex);
                history = std::move(loaded);
            }

            return true;
        }
        catch (...)
        {
            return false;
        }
    }

    void ClipboardService::garbageCollectImages(HashSet<String> const& referenced) const
    {
        try
        {
            if (!FileUtilities::exists(Path(imagesDir)))
                return;

            for (auto const& filePath : FileUtilities::listFiles(Path(imagesDir)))
            {
                String rel = String("images/") + String(filePath.filename().stdString());
                if (!referenced.contains(rel))
                {
                    FileUtilities::remove(filePath);
                }
            }
        }
        catch (...)
        {
        }
    }

    bool ClipboardService::saveToDisk()
    {
        try
        {
            nlohmann::json j;
            j["version"] = 1;
            j["items"] = nlohmann::json::array();
            HashSet<String> referenced;
            {
                std::lock_guard<std::mutex> lock(mutex);
                for (auto const& ci : history)
                {
                    nlohmann::json o;
                    o["timestampMs"] = ci.timestampMs;
                    switch (ci.kind)
                    {
                        case ClipboardItemKind::Text:
                            o["kind"] = "Text";
                            break;
                        case ClipboardItemKind::Link:
                            o["kind"] = "Link";
                            break;
                        case ClipboardItemKind::Email:
                            o["kind"] = "Email";
                            break;
                        case ClipboardItemKind::Color:
                            o["kind"] = "Color";
                            break;
                        case ClipboardItemKind::Image:
                            o["kind"] = "Image";
                            break;
                        case ClipboardItemKind::Files:
                            o["kind"] = "Files";
                            break;
                    }

                    if (ci.kind == ClipboardItemKind::Text || ci.kind == ClipboardItemKind::Link || ci.kind == ClipboardItemKind::Email)
                    {
                        o["text"] = ci.text;
                    }

                    if (ci.kind == ClipboardItemKind::Files)
                    {
                        o["files"] = ci.filePaths;
                    }

                    if (ci.kind == ClipboardItemKind::Color)
                    {
                        o["colorRGBA"] = ci.colorRGBA;
                    }

                    if (ci.kind == ClipboardItemKind::Image && !ci.imagePng.isEmpty())
                    {
                        String name = toHexSHA1(ci.imagePng) + ".png";
                        String rel = String("images/") + name;
                        String full = imagesDir + "/" + name;
                        if (!FileUtilities::exists(Path(full)))
                            writeBinaryFile(full, ci.imagePng);
                        nlohmann::json im;
                        im["file"] = rel;
                        o["image"] = im;
                        referenced.insert(rel);
                    }
                    o["sourceAppId"] = ci.sourceAppId;
                    o["sourceAppName"] = ci.sourceAppName;

                    if (!ci.sourceAppIconPng.isEmpty())
                    {
                        String iconRel = String("app-icons/") + (ci.sourceAppId.isEmpty() ? toHexSHA1(ci.sourceAppIconPng) : ci.sourceAppId) + ".png";
                        String iconDir = storageDir + "/app-icons";
                        ensureDirectory(iconDir);
                        FileUtilities::writeBytesToFile(Path(iconDir) / Path(iconRel).filename(), ci.sourceAppIconPng);
                        o["sourceAppIcon"] = iconRel;
                    }
                    j["items"].push_back(std::move(o));
                }
            }
            // Write JSON atomically
            String tmp = jsonPath + ".tmp";
            String bak = jsonPath + ".bak";
            {
                String text = j.dump(2);
                if (!FileUtilities::writeStringToFile(Path(tmp), static_cast<StringView>(text)))
                {
                    return false;
                }
            }

            if (FileUtilities::exists(Path(jsonPath)))
            {
                FileUtilities::rename(Path(jsonPath), Path(bak), true);
            }
            {
                FileUtilities::rename(Path(tmp), Path(jsonPath), true);
            }

            garbageCollectImages(referenced);
            return true;
        }
        catch (...)
        {
            return false;
        }
    }
}
