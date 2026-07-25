#include "Mosaic/UI/Views/GameContentView.hpp"
#include "Mosaic/Core/StringUtilities.hpp"

#include "Mosaic/Providers/ArchiveProvider.hpp"
#include "Mosaic/UI/Common.hpp"

#include <filesystem>

namespace Mosaic
{
    GameContentView::GameContentView(String const& id,
                                     String const& path,
                                     SystemService* system,
                                     ExtensionService* extensions)
        : DocumentView(id, "Game Content", "📦")
        , archivePath(path)
        , systemService(system)
        , extensionService(extensions)
    {
    }

    bool GameContentView::initialize()
    {
        if (extensionService == nullptr || systemService == nullptr)
        {
            return false;
        }
        Provider* base = extensionService->getProviderForFile(archivePath, "archive");
        ArchiveProvider* archiveProvider = dynamic_cast<ArchiveProvider*>(base);
        if (archiveProvider == nullptr)
        {
            return false;
        }
        archiveEnumerator = std::make_unique<ArchiveEnumerator>(archiveProvider, archivePath, systemService);
        if (!archiveEnumerator->openArchive())
        {
            archiveEnumerator.reset();
            return false;
        }
        setTitle(std::filesystem::path(archivePath).filename().string());
        loadEntries();
        return true;
    }

    void GameContentView::finalize()
    {
        archiveEnumerator.reset();
    }

    void GameContentView::loadEntries()
    {
        entries.removeAll();
        if (!archiveEnumerator)
        {
            return;
        }
        Vector<FileInfo> all = archiveEnumerator->enumerateDirectory("");
        entries.reserve(all.getCount());
        for (auto const& e : all)
        {
            // In raw WAD view, suppress synthetic sub-lumps like PLAYPAL!n, COLORMAP!n
            if (e.name.findFirstOf('!') != String::InvalidIndex)
            {
                continue;
            }
            entries.append(e);
        }
    }

    void GameContentView::renderToolbar()
    {
        if (ImGui::beginChild("ContentToolBar", ImVec2(0, 32), ImGui::ChildFlags::FrameStyle, ImGui::WindowFlags::NoScrollbar))
        {
            ImGui::textDisabled("%zu entries", entries.getCount());
            ImGui::sameLine();
            if (!parsedEntryName.isEmpty())
            {
                if (ImGui::button("Back to Lumps"))
                {
                    clearParsed();
                }
                ImGui::sameLine();
                ImGui::textDisabled("Viewing: %s", parsedEntryName);
            }
        }
        ImGui::endChild();
    }

    void GameContentView::renderTable()
    {
        if (ImGui::beginTable("WADEntries", 4, ImGui::TableFlags::Resizable | ImGui::TableFlags::RowBg | ImGui::TableFlags::ScrollY | ImGui::TableFlags::Borders))
        {
            ImGui::tableSetupColumn("ID", ImGui::TableColumnFlags::WidthFixed, 80.0f);
            ImGui::tableSetupColumn("Name", ImGui::TableColumnFlags::WidthStretch);
            ImGui::tableSetupColumn("Size", ImGui::TableColumnFlags::WidthFixed, 100.0f);
            ImGui::tableSetupColumn("Type", ImGui::TableColumnFlags::WidthFixed, 120.0f);
            ImGui::tableHeadersRow();

            for (size_t i = 0; i < entries.getCount(); ++i)
            {
                FileInfo const& e = entries[i];
                ImGui::tableNextRow();
                ImGui::TableNextColumn();
                ImGui::text("%zu", i);
                ImGui::TableNextColumn();
                // Ensure unique ID even if names repeat by suffixing with index
                String const label = e.name + "##entry_" + StringUtilities::toString(i);
                bool const isSelected = (static_cast<int>(i) == selectedIndex);
                bool clicked = ImGui::selectable(label, isSelected, ImGui::SelectableFlags::SpanAllColumns | ImGui::SelectableFlags::AllowDoubleClick);
                bool doubleClick = ImGui::isItemHovered() && ImGui::isMouseDoubleClicked(0);
                if (clicked)
                {
                    selectedIndex = static_cast<int>(i);
                }
                if (doubleClick)
                {
                    selectedIndex = static_cast<int>(i);
                    openParsed(e);
                }
                // Context menu: Open, Open As > Text, Binary (bind to the selectable item)
                if (ImGui::beginPopupContextItem())
                {
                    if (ImGui::menuItem("📄 Open"))
                    {
                        openParsed(e);
                    }

                    if (ImGui::beginMenu("Open As"))
                    {
                        if (ImGui::menuItem("📄 Text"))
                        {
                            if (onFileAction)
                                onFileAction(e, "open_with_text");
                        }

                        if (ImGui::menuItem("🔢 Binary"))
                        {
                            if (onFileAction)
                                onFileAction(e, "open_with_binary");
                        }
                        ImGui::endMenu();
                    }
                    ImGui::endPopup();
                }
                ImGui::TableNextColumn();
                ImGui::text("%llu", static_cast<uint64>(e.size));
                ImGui::TableNextColumn();
                ImGui::text("Lump");
            }
            ImGui::endTable();
        }
    }

    void GameContentView::renderParsedPanel()
    {
        if (parsedEntryName.isEmpty())
            return;
        ImGui::separator();
        ImGui::textDisabled("%s", parsedEntryName);
        if (!parsedError.isEmpty())
        {
            ImGui::text(parsedError);
            return;
        }

        if (parsedColumns.isEmpty())
            return;
        if (ImGui::beginTable("ParsedTable", static_cast<int>(parsedColumns.getCount()), ImGui::TableFlags::RowBg | ImGui::TableFlags::Borders | ImGui::TableFlags::Resizable | ImGui::TableFlags::ScrollY))
        {
            for (auto const& col : parsedColumns)
            {
                ImGui::tableSetupColumn(col);
            }
            ImGui::tableHeadersRow();

            for (auto const& row : parsedRows)
            {
                ImGui::tableNextRow();
                for (size_t c = 0; c < parsedColumns.getCount(); ++c)
                {
                    ImGui::TableNextColumn();
                    String const& v = (c < row.getCount()) ? row[c] : String();
                    ImGui::text(v);
                }
            }
            ImGui::endTable();
        }
    }

    void GameContentView::clearParsed()
    {
        parsedEntryName.removeAll();
        parsedColumns.removeAll();
        parsedRows.removeAll();
        parsedError.removeAll();
    }

    static uint16_t readLE16(Vector<uint8> const& d, size_t off)
    {
        if (off + 2 > d.getCount())
            return 0;
        return static_cast<uint16_t>(d[off] | (static_cast<uint16_t>(d[off + 1]) << 8));
    }

    void GameContentView::openParsed(FileInfo const& e)
    {
        parsedEntryName = e.name;
        parsedColumns.removeAll();
        parsedRows.removeAll();
        parsedError.removeAll();
        if (!archiveEnumerator)
        {
            parsedError = "No archive";
            return;
        }
        Vector<uint8> data = archiveEnumerator->readEntryData(e.fullPath);
        // Map-related lumps commonly present: THINGS, VERTEXES, SECTORS, LINEDEFS
        String upper = StringUtilities::toUpper(e.name);
        bool ok = false;
        if (upper == "THINGS")
            ok = parseThings(data);
        else if (upper == "VERTEXES")
            ok = parseVertexes(data);
        else if (upper == "SECTORS")
            ok = parseSectors(data);
        else if (upper == "LINEDEFS")
            ok = parseLinedefs(data);
        else if (upper == "SIDEDEFS")
            ok = parseSidedefs(data);
        else if (upper == "SEGS")
            ok = parseSegs(data);
        else if (upper == "SSECTORS")
            ok = parseSsectors(data);
        else if (upper == "NODES")
            ok = parseNodes(data);
        else if (upper == "REJECT")
            ok = parseReject(data);
        else if (upper == "BLOCKMAP")
            ok = parseBlockmap(data);
        if (!ok)
        {
            parsedError = "Unsupported or invalid lump.";
        }
    }

    bool GameContentView::parseThings(Vector<uint8> const& data)
    {
        // Each THING is 10 bytes: x(int16), y(int16), angle(int16), type(int16), flags(int16)
        if (data.getCount() % 10 != 0)
            return false;
        parsedColumns = {"X", "Y", "Angle", "Type", "Flags"};

        for (size_t off = 0; off + 10 <= data.getCount(); off += 10)
        {
            int16_t x = static_cast<int16_t>(readLE16(data, off + 0));
            int16_t y = static_cast<int16_t>(readLE16(data, off + 2));
            uint16_t angle = readLE16(data, off + 4);
            uint16_t type = readLE16(data, off + 6);
            uint16_t flags = readLE16(data, off + 8);
            parsedRows.append({StringUtilities::toString(x), StringUtilities::toString(y), StringUtilities::toString(angle), StringUtilities::toString(type), StringUtilities::toString(flags)});
        }
        return true;
    }

    bool GameContentView::parseVertexes(Vector<uint8> const& data)
    {
        // Each VERTEX is 4 bytes: x(int16), y(int16)
        if (data.getCount() % 4 != 0)
            return false;
        parsedColumns = {"X", "Y"};

        for (size_t off = 0; off + 4 <= data.getCount(); off += 4)
        {
            int16_t x = static_cast<int16_t>(readLE16(data, off + 0));
            int16_t y = static_cast<int16_t>(readLE16(data, off + 2));
            parsedRows.append({StringUtilities::toString(x), StringUtilities::toString(y)});
        }
        return true;
    }

    bool GameContentView::parseSectors(Vector<uint8> const& data)
    {
        // Each SECTOR is 26 bytes: floor(int16), ceiling(int16), floorTex[8], ceilTex[8], light(int16), type(int16), tag(int16)
        if (data.getCount() % 26 != 0)
            return false;
        parsedColumns = {"FloorZ", "CeilZ", "FloorTex", "CeilTex", "Light", "Type", "Tag"};

        for (size_t off = 0; off + 26 <= data.getCount(); off += 26)
        {
            int16_t floorZ = static_cast<int16_t>(readLE16(data, off + 0));
            int16_t ceilZ = static_cast<int16_t>(readLE16(data, off + 2));
            String floorTex(reinterpret_cast<char const*>(&data[off + 4]), 8);
            String ceilTex(reinterpret_cast<char const*>(&data[off + 12]), 8);
            uint16_t light = readLE16(data, off + 20);
            uint16_t type = readLE16(data, off + 22);
            uint16_t tag = readLE16(data, off + 24);
            // Trim trailing spaces
            auto trim = [](String s)
            {
                size_t p = s.find_last_not_of(' ');
                if (p == String::InvalidIndex)
                    return String();
                return s.substring(0, p + 1);
            };
            parsedRows.append({StringUtilities::toString(floorZ), StringUtilities::toString(ceilZ), trim(floorTex), trim(ceilTex), StringUtilities::toString(light), StringUtilities::toString(type), StringUtilities::toString(tag)});
        }
        return true;
    }

    bool GameContentView::parseLinedefs(Vector<uint8> const& data)
    {
        // Each LINEDEF is 14 bytes: v1(u16), v2(u16), flags(u16), type(u16), tag(u16), rightSidedef(u16), leftSidedef(u16)
        if (data.getCount() % 14 != 0)
            return false;
        parsedColumns = {"V1", "V2", "Flags", "Type", "Tag", "Right", "Left"};

        for (size_t off = 0; off + 14 <= data.getCount(); off += 14)
        {
            uint16_t v1 = readLE16(data, off + 0);
            uint16_t v2 = readLE16(data, off + 2);
            uint16_t flags = readLE16(data, off + 4);
            uint16_t type = readLE16(data, off + 6);
            uint16_t tag = readLE16(data, off + 8);
            uint16_t right = readLE16(data, off + 10);
            uint16_t left = readLE16(data, off + 12);
            parsedRows.append({StringUtilities::toString(v1), StringUtilities::toString(v2), StringUtilities::toString(flags), StringUtilities::toString(type), StringUtilities::toString(tag), StringUtilities::toString(right), StringUtilities::toString(left)});
        }
        return true;
    }

    bool GameContentView::parseSidedefs(Vector<uint8> const& data)
    {
        // Each SIDEDEF is 30 bytes: x_off(i16), y_off(i16), upperTex[8], lowerTex[8], midTex[8], sector(u16)
        if (data.getCount() % 30 != 0)
            return false;
        parsedColumns = {"XOff", "YOff", "Upper", "Lower", "Middle", "Sector"};
        auto trim8 = [](char const* p)
        {
            String s(p, 8);
            size_t q = s.find_last_not_of(' ');
            return q == String::InvalidIndex ? String() : String(s.substring(0, q + 1));
        };

        for (size_t off = 0; off + 30 <= data.getCount(); off += 30)
        {
            int16_t xoff = static_cast<int16_t>(readLE16(data, off + 0));
            int16_t yoff = static_cast<int16_t>(readLE16(data, off + 2));
            String upper = trim8(reinterpret_cast<char const*>(&data[off + 4]));
            String lower = trim8(reinterpret_cast<char const*>(&data[off + 12]));
            String middle = trim8(reinterpret_cast<char const*>(&data[off + 20]));
            uint16_t sector = readLE16(data, off + 28);
            parsedRows.append({StringUtilities::toString(xoff), StringUtilities::toString(yoff), upper, lower, middle, StringUtilities::toString(sector)});
        }
        return true;
    }

    bool GameContentView::parseSegs(Vector<uint8> const& data)
    {
        // Each SEG is 12 bytes: v_start(u16), v_end(u16), angle(u16), linedef(u16), dir(u16), offset(u16)
        if (data.getCount() % 12 != 0)
            return false;
        parsedColumns = {"VStart", "VEnd", "Angle", "LineDef", "Dir", "Offset"};

        for (size_t off = 0; off + 12 <= data.getCount(); off += 12)
        {
            uint16_t vstart = readLE16(data, off + 0);
            uint16_t vend = readLE16(data, off + 2);
            uint16_t angle = readLE16(data, off + 4);
            uint16_t linedef = readLE16(data, off + 6);
            uint16_t dir = readLE16(data, off + 8);
            uint16_t offset = readLE16(data, off + 10);
            parsedRows.append({StringUtilities::toString(vstart), StringUtilities::toString(vend), StringUtilities::toString(angle), StringUtilities::toString(linedef), StringUtilities::toString(dir), StringUtilities::toString(offset)});
        }
        return true;
    }

    bool GameContentView::parseSsectors(Vector<uint8> const& data)
    {
        // Each SSECTOR is 4 bytes: seg_count(u16), first_seg(u16)
        if (data.getCount() % 4 != 0)
            return false;
        parsedColumns = {"SegCount", "FirstSeg"};

        for (size_t off = 0; off + 4 <= data.getCount(); off += 4)
        {
            uint16_t segCount = readLE16(data, off + 0);
            uint16_t firstSeg = readLE16(data, off + 2);
            parsedRows.append({StringUtilities::toString(segCount), StringUtilities::toString(firstSeg)});
        }
        return true;
    }

    bool GameContentView::parseNodes(Vector<uint8> const& data)
    {
        // Each NODE is 28 bytes: partition x(i16), y(i16), dx(i16), dy(i16), bbox[2][4][i16], child[2](u16)
        if (data.getCount() % 28 != 0)
            return false;
        parsedColumns = {"Px", "Py", "Dx", "Dy", "BBox0L", "BBox0B", "BBox0R", "BBox0T", "BBox1L", "BBox1B", "BBox1R", "BBox1T", "Child0", "Child1"};

        for (size_t off = 0; off + 28 <= data.getCount(); off += 28)
        {
            int16_t px = static_cast<int16_t>(readLE16(data, off + 0));
            int16_t py = static_cast<int16_t>(readLE16(data, off + 2));
            int16_t dx = static_cast<int16_t>(readLE16(data, off + 4));
            int16_t dy = static_cast<int16_t>(readLE16(data, off + 6));
            int16_t b0l = static_cast<int16_t>(readLE16(data, off + 8));
            int16_t b0b = static_cast<int16_t>(readLE16(data, off + 10));
            int16_t b0r = static_cast<int16_t>(readLE16(data, off + 12));
            int16_t b0t = static_cast<int16_t>(readLE16(data, off + 14));
            int16_t b1l = static_cast<int16_t>(readLE16(data, off + 16));
            int16_t b1b = static_cast<int16_t>(readLE16(data, off + 18));
            int16_t b1r = static_cast<int16_t>(readLE16(data, off + 20));
            int16_t b1t = static_cast<int16_t>(readLE16(data, off + 22));
            uint16_t child0 = readLE16(data, off + 24);
            uint16_t child1 = readLE16(data, off + 26);
            parsedRows.append({StringUtilities::toString(px), StringUtilities::toString(py), StringUtilities::toString(dx), StringUtilities::toString(dy), StringUtilities::toString(b0l), StringUtilities::toString(b0b), StringUtilities::toString(b0r), StringUtilities::toString(b0t), StringUtilities::toString(b1l), StringUtilities::toString(b1b), StringUtilities::toString(b1r), StringUtilities::toString(b1t), StringUtilities::toString(child0), StringUtilities::toString(child1)});
        }
        return true;
    }

    bool GameContentView::parseReject(Vector<uint8> const& data)
    {
        // REJECT is a bitset: N*N bits where N is sector count. Show size/bytes summary.
        parsedColumns = {"Bytes"};
        parsedRows.removeAll();
        parsedRows.append({StringUtilities::toString(static_cast<uint64>(data.getCount()))});
        return true;
    }

    bool GameContentView::parseBlockmap(Vector<uint8> const& data)
    {
        // BLOCKMAP: first 8 bytes are origin (i16 x,y) and width/height (u16). Then offset table.
        if (data.getCount() < 8)
            return false;
        int16_t originX = static_cast<int16_t>(readLE16(data, 0));
        int16_t originY = static_cast<int16_t>(readLE16(data, 2));
        uint16_t width = readLE16(data, 4);
        uint16_t height = readLE16(data, 6);
        parsedColumns = {"OriginX", "OriginY", "Width", "Height", "Bytes"};
        parsedRows.append({StringUtilities::toString(originX), StringUtilities::toString(originY), StringUtilities::toString(width), StringUtilities::toString(height), StringUtilities::toString(static_cast<uint64>(data.getCount()))});
        return true;
    }

    void GameContentView::render()
    {
        renderToolbar();
        renderParsedPanel();
        renderTable();
    }
}
