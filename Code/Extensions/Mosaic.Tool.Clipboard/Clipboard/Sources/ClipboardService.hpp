#pragma once

#include "Mosaic/Core/Common.hpp"
#include "Mosaic/Core/HashSet.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Core/Types.hpp"
#include "Mosaic/Core/Foundation.hpp"

#include <atomic>
#include <functional>
#include <mutex>
#include <thread>

namespace Mosaic
{
    enum class ClipboardItemKind
    {
        Text,
        Link,
        Email,
        Color,
        Image,
        Files,
    };

    struct ClipboardItem final
    {
        ClipboardItemKind kind = ClipboardItemKind::Text;
        String text;
        Vector<String> filePaths;
        Vector<uint8> imagePng;
        uint64_t timestampMs = 0;
        String sourceAppId;
        String sourceAppName;
        Vector<uint8> sourceAppIconPng;
        uint32_t colorRGBA = 0;  // valid when kind==Color (RGBA 8-bit per channel)
    };

    // Alias for clipboard change callback
    using ClipboardChangedCallback = std::function<void(Vector<ClipboardItem> const&)>;  // change broadcast

    class ClipboardService
    {
    public:
        ClipboardService() = default;
        ~ClipboardService() = default;

        bool initialize();
        void finalize();

        void setMonitoringEnabled(bool enabled);
        bool isMonitoringEnabled() const;

        void clearHistory();
        void setMaxItems(size_t maxItems);

        Vector<ClipboardItem> const& getHistory() const;
        Vector<ClipboardItem> getHistorySnapshot() const;
        void setChangedCallback(ClipboardChangedCallback cb);

        void copyText(String const& text);
        void copyFiles(Vector<String> const& paths);
        void copyImage(Vector<uint8> const& pngBytes);
        void removeItemAt(size_t index);

        void poll();

    private:
        void runMonitorLoop();
        bool loadFromDisk();
        bool saveToDisk();
        String resolveStorageDir() const;
        static String toHexSHA1(Vector<uint8> const& data);
        bool ensureDirectory(String const& path) const;
        bool writeBinaryFile(String const& path, Vector<uint8> const& data) const;
        bool readBinaryFile(String const& path, Vector<uint8>& out) const;
        void garbageCollectImages(HashSet<String> const& referenced) const;

        mutable std::mutex mutex;
        Vector<ClipboardItem> history;
        ClipboardChangedCallback changedCallback;
        std::atomic<bool> monitoringEnabled{true};
        size_t maxItems = 100;
        String lastClipboardText;
        String lastClipboardImageHash;
        std::atomic<bool> stopRequested{false};
        std::thread monitorThread;

        // Persistence paths
        String storageDir;  // .../Mosaic.Tool.Clipboard
        String imagesDir;   // storageDir + "/images"
        String jsonPath;    // storageDir + "/.clipboard.json"
    };
}
