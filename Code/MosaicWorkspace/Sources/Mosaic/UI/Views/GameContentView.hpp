#pragma once

#include "Mosaic/Extensions/ExtensionService.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Storage/ArchiveEnumerator.hpp"
#include "Mosaic/Storage/FileInfo.hpp"
#include "Mosaic/UI/View.hpp"

#include "Mosaic/Core/Pointers.hpp"

namespace Mosaic
{
    class GameContentView final : public DocumentView
    {
    public:
        using FileActionCallback = std::function<void(FileInfo const& file, String const& action)>;

    private:
        SystemService* systemService = nullptr;
        ExtensionService* extensionService = nullptr;
        std::unique_ptr<ArchiveEnumerator> archiveEnumerator;
        Vector<FileInfo> entries;
        FileActionCallback onFileAction = nullptr;
        int selectedIndex = -1;  // single selection only

        // Parsed view state (for supported Doom map lumps)
        String parsedEntryName;
        Vector<String> parsedColumns;
        Vector<Vector<String>> parsedRows;
        String parsedError;

    public:
        GameContentView(String const& id,
                        String const& archivePath,
                        SystemService* system,
                        ExtensionService* extensions);

        bool initialize() override;
        void finalize() override;
        void render() override;

        void setFileActionCallback(FileActionCallback cb)
        {
            onFileAction = std::move(cb);
        }

    private:
        void loadEntries();
        void renderToolbar();
        void renderTable();
        void renderParsedPanel();
        void clearParsed();
        void openParsed(FileInfo const& e);
        bool parseThings(Vector<uint8> const& data);
        bool parseVertexes(Vector<uint8> const& data);
        bool parseSectors(Vector<uint8> const& data);
        bool parseLinedefs(Vector<uint8> const& data);
        bool parseSidedefs(Vector<uint8> const& data);
        bool parseSegs(Vector<uint8> const& data);
        bool parseSsectors(Vector<uint8> const& data);
        bool parseNodes(Vector<uint8> const& data);
        bool parseReject(Vector<uint8> const& data);
        bool parseBlockmap(Vector<uint8> const& data);
    };
}
