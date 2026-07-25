#include "HexWidget.hpp"

#include "Ark/Collections/ByteOrder.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/FontService.hpp"
#include "Mosaic/UI/KeybindingService.hpp"
#include "Mosaic/UI/Utilities.hpp"

#include <algorithm>

namespace Mosaic::UI
{
    constexpr int MinBytesPerRow = 8;
    constexpr int MaxBytesPerRow = 128;

    void HexWidget::copySelectionAsHex()
    {
        if (data == nullptr)
        {
            return;
        }

        int selA = (selectionStart >= 0) ? selectionStart : selectedByteIndex;
        int selB = (selectionEnd >= 0) ? selectionEnd : selectedByteIndex;
        
        if (selA > selB)
        {
            std::swap(selA, selB);
        }
        
        if (selA >= 0 && selB >= 0 && static_cast<size_t>(selB) < data->getCount())
        {
            String result;
            for (int i = selA; i <= selB; ++i)
            {
                if (i > selA)
                {
                    result.append(' ');
                }
                char buf[8];
                snprintf(buf, sizeof(buf), "%02X", static_cast<unsigned>((*data)[static_cast<size_t>(i)]));
                result.append(buf);
            }
            
            if (auto* service = MOSAIC_SERVICE(SystemService))
            {
                service->copyToClipboard(result);
            }
        }
    }

    void HexWidget::render(char const* idPrefix)
    {
        if (data == nullptr)
        {
            return;
        }

        ::ImFont* monoFont = monoFontPtr;
        if (monoFont == nullptr)
        {
            monoFont = MOSAIC_SERVICE(UI::FontService) ? MOSAIC_SERVICE(UI::FontService)->getMonospaceFont() : nullptr;
        }

        {
            UI::ScopedFont scopedFont(monoFont);
            renderContent(idPrefix);
        }
    }

    void HexWidget::renderContent(char const* idPrefix)
    {
        hoveredByteIndex = -1;
        ImVec2 const paneAvail = ImGui::getContentSize();

        int numColumns = (showOffsets ? 1 : 0) + 1 + (showAscii ? 1 : 0);
        ImGui::TableFlags const tableFlags = ImGui::TableFlags::Borders | ImGui::TableFlags::RowBg |
                                             ImGui::TableFlags::ScrollY | ImGui::TableFlags::ScrollX |
                                             ImGui::TableFlags::SizingFixedFit | ImGui::TableFlags::NoSavedSettings;
        if (ImGui::beginTable(String(idPrefix).append(":HexTable"), numColumns, tableFlags, ImVec2(0, 0)))
        {
            float const chW = ImGui::measureText("0").x;
            ImGuiStyle const& styleLocal = ImGui::getStyle();
            float const cp = styleLocal.CellPadding.x * 2.0f;
            float const offsetW = showOffsets ? (ImGui::measureText("0x00000000").x + cp) : 0.0f;
            float hexW = ((bytesPerRow * 3) - 1) * chW + cp;
            float asciiW = showAscii ? (bytesPerRow * chW + cp) : 0.0f;
            float const borderExtra = (static_cast<int>(tableFlags & ImGui::TableFlags::Borders) != 0)
                                        ? static_cast<float>(((numColumns > 0) ? (numColumns + 1) : 0))
                                        : 0.0f;

            if (stretchToFit)
            {
                float const availX = paneAvail.x;
                float const remaining = std::max(0.0f, availX - (showOffsets ? offsetW : 0.0f));

                int fitted = bytesPerRow;
                if (chW > 0.0f)
                {
                    if (showAscii)
                    {
                        float const t = (remaining - (2.0f * cp) - borderExtra) / chW;
                        fitted = static_cast<int>(std::floor((t + 1.0f) / 4.0f));
                    }
                    else
                    {
                        float const t = (remaining - cp - borderExtra) / chW;
                        fitted = static_cast<int>(std::floor((t + 1.0f) / 3.0f));
                    }
                }

                fitted = std::max(MinBytesPerRow, std::min(fitted, MaxBytesPerRow));

                for (;;)
                {
                    float const testHexW = ((fitted * 3) - 1) * chW + cp;
                    float const testAsciiW = showAscii ? (fitted * chW + cp) : 0.0f;
                    float const totalNeed = (showOffsets ? offsetW : 0.0f) + borderExtra + testHexW + (showAscii ? testAsciiW : 0.0f);

                    if (totalNeed <= availX || fitted <= MinBytesPerRow)
                    {
                        break;
                    }
                    --fitted;
                }

                if (fitted != bytesPerRow)
                {
                    bytesPerRow = fitted;
                }

                hexW = ((bytesPerRow * 3) - 1) * chW + cp;
                asciiW = showAscii ? (bytesPerRow * chW + cp) : 0.0f;
            }

            if (showOffsets)
            {
                ImGui::tableSetupColumn("Offset", ImGui::TableColumnFlags::WidthFixed | ImGui::TableColumnFlags::NoResize | ImGui::TableColumnFlags::NoReorder | ImGui::TableColumnFlags::NoHide, offsetW);
            }

            ImGui::tableSetupColumn("Hex", ImGui::TableColumnFlags::WidthFixed | ImGui::TableColumnFlags::NoResize | ImGui::TableColumnFlags::NoReorder | ImGui::TableColumnFlags::NoHide, hexW);

            if (showAscii)
            {
                ImGui::tableSetupColumn("ASCII", ImGui::TableColumnFlags::WidthFixed | ImGui::TableColumnFlags::NoResize | ImGui::TableColumnFlags::NoReorder | ImGui::TableColumnFlags::NoHide, asciiW);
            }

            ImGui::tableHeadersRow();

            size_t const totalRows = ((data->isEmpty() || bytesPerRow <= 0) ? 0 : ((data->getCount() + static_cast<size_t>(bytesPerRow) - 1) / static_cast<size_t>(bytesPerRow)));
            ImGuiListClipper clipper;
            clipper.Begin(static_cast<int>(totalRows), ImGui::GetTextLineHeightWithSpacing());

            while (clipper.Step())
            {
                for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row)
                {
                    size_t const base = static_cast<size_t>(row) * static_cast<size_t>(bytesPerRow);
                    size_t const rowEnd = std::min(base + static_cast<size_t>(bytesPerRow), data->getCount());

                    ImGui::tableNextRow();
                    int column = 0;

                    if (showOffsets)
                    {
                        ImGui::tableSetColumnIndex(column++);
                        char off[32];
                        snprintf(off, sizeof(off), "0x%08zX", base);
                        ImGui::text(off);
                    }

                    // Hex column
                    {
                        ImGui::tableSetColumnIndex(column++);
                        ImDrawList* drawList = ImGui::GetWindowDrawList();
                        ImVec2 basePos = ImGui::GetCursorScreenPos();
                        ImVec2 origPos = basePos;
                        float const chWLocal = ImGui::measureText("0").x;
                        ImGuiStyle const& styleLocal2 = ImGui::getStyle();
                        float const cpLocal = styleLocal2.CellPadding.x * 2.0f;
                        float const step = 3.0f * chWLocal;
                        ImU32 const col = ImGui::getColorU32(ImGui::Color::Text);
                        float const lineH = ImGui::GetTextLineHeight();
                        ImU32 const selFill = ImGui::getColorU32(ImGui::Color::Header);
                        ImU32 const selOutline = ImGui::getColorU32(ImGui::Color::Border);
                        ImU32 const hovOutline = ImGui::getColorU32(ImGui::Color::HeaderHovered);

                        ImGui::pushID(row);
                        ImGui::setCursorScreenPos(origPos);
                        float const hexRegionW = ((bytesPerRow * 3) - 1) * chWLocal + cpLocal;

                        if (ImGui::invisibleButton("##hexRow", ImVec2(hexRegionW, lineH)))
                        {
                            ImVec2 mp = ImGui::GetIO().MousePos;
                            float relX = mp.x - basePos.x;
                            int idxInRow = static_cast<int>(std::floor(relX / step));

                            if (idxInRow >= 0 && idxInRow < bytesPerRow && (base + static_cast<size_t>(idxInRow)) < rowEnd)
                            {
                                selectedByteIndex = static_cast<int>(base + static_cast<size_t>(idxInRow));
                                selectionSource = SelectionSource::Hex;
                                ImGuiIO& io = ImGui::GetIO();
                                if (!io.KeyShift && !io.KeyCtrl && !io.KeySuper && !io.KeyAlt)
                                {
                                    selectionStart = selectedByteIndex;
                                    selectionEnd = selectedByteIndex;
                                }
                            }
                        }

                        if (ImGui::isItemClicked(ImGui::MouseButton::Right))
                        {
                            ImVec2 mp = ImGui::GetIO().MousePos;
                            float relX = mp.x - basePos.x;
                            int idxInRow = static_cast<int>(std::floor(relX / step));
                            if (idxInRow >= 0 && idxInRow < bytesPerRow && (base + static_cast<size_t>(idxInRow)) < rowEnd)
                            {
                                hoveredByteIndex = static_cast<int>(base + static_cast<size_t>(idxInRow));
                                hoveredSource = SelectionSource::Hex;
                                ImGui::openPopup("HexRowCtx");
                            }
                        }

                        int hoveredIdxInRow = -1;
                        if (ImGui::isItemHovered())
                        {
                            ImVec2 mp = ImGui::GetIO().MousePos;
                            float relX = mp.x - basePos.x;
                            int idxInRow = static_cast<int>(std::floor(relX / step));

                            if (idxInRow >= 0 && idxInRow < bytesPerRow && (base + static_cast<size_t>(idxInRow)) < rowEnd)
                            {
                                hoveredIdxInRow = idxInRow;
                                int const byteIndex = static_cast<int>(base + static_cast<size_t>(idxInRow));
                                hoveredByteIndex = byteIndex;
                                hoveredSource = SelectionSource::Hex;

                                if (ImGui::isMouseClicked(ImGui::MouseButton::Left))
                                {
                                    ImGuiIO& io = ImGui::GetIO();

                                    if (io.KeyShift)
                                    {
                                        if (selectionStart < 0)
                                            selectionStart = (selectedByteIndex >= 0) ? selectedByteIndex : byteIndex;
                                        selectionEnd = byteIndex;
                                    }
                                    else
                                    {
                                        selectionStart = byteIndex;
                                        selectionEnd = byteIndex;
                                    }

                                    selectedByteIndex = byteIndex;
                                    selectionSource = SelectionSource::Hex;
                                    selectingWithMouse = true;
                                }
                                else if (ImGui::isMouseDown(ImGui::MouseButton::Left) && selectingWithMouse)
                                {
                                    selectionEnd = byteIndex;
                                    selectedByteIndex = byteIndex;
                                    selectionSource = SelectionSource::Hex;
                                }
                            }
                        }

                        // Extend selection while holding LMB across rows within hex column bounds
                        if (selectingWithMouse && ImGui::isMouseDown(ImGui::MouseButton::Left))
                        {
                            ImVec2 mp = ImGui::GetIO().MousePos;
                            float const rowTop = basePos.y;
                            float const rowBottom = basePos.y + lineH;
                            float const colLeft = basePos.x;
                            float const colRight = basePos.x + (((bytesPerRow * 3) - 1) * chWLocal + cpLocal);

                            if (mp.y >= rowTop && mp.y < rowBottom && mp.x >= colLeft && mp.x < colRight)
                            {
                                float relX = mp.x - basePos.x;
                                int idxInRow = static_cast<int>(std::floor(relX / step));
                                idxInRow = std::max(0, std::min(idxInRow, bytesPerRow - 1));
                                size_t maxIdx = rowEnd > base ? (rowEnd - base) : 0;

                                if (maxIdx > 0)
                                {
                                    if (static_cast<size_t>(idxInRow) >= maxIdx)
                                        idxInRow = static_cast<int>(maxIdx) - 1;
                                    int bi = static_cast<int>(base + static_cast<size_t>(idxInRow));
                                    selectionEnd = bi;
                                    selectedByteIndex = bi;
                                    selectionSource = SelectionSource::Hex;
                                }
                            }
                        }

                        if (selectingWithMouse && ImGui::isMouseReleased(ImGui::MouseButton::Left))
                        {
                            selectingWithMouse = false;
                        }

                        {
                            int selA = (selectionStart >= 0) ? selectionStart : selectedByteIndex;
                            int selB = (selectionEnd >= 0) ? selectionEnd : selectedByteIndex;

                            if (selA >= 0 && selB >= 0)
                            {
                                if (selA > selB)
                                {
                                    std::swap(selA, selB);
                                }

                                int rowStart = static_cast<int>(base);
                                int rowStop = static_cast<int>(rowEnd) - 1;
                                int s = std::max(selA, rowStart);
                                int e = std::min(selB, rowStop);

                                for (int bi = s; bi <= e; ++bi)
                                {
                                    int idxInRow2 = bi - rowStart;
                                    float pxSel = std::floor(basePos.x + static_cast<float>(idxInRow2) * step + 0.5f);
                                    ImVec2 rectMinSel(pxSel, basePos.y);
                                    ImVec2 rectMaxSel(pxSel + (2.0f * chWLocal), basePos.y + lineH);
                                    drawList->AddRectFilled(rectMinSel, rectMaxSel, selFill);
                                    drawList->AddRect(rectMinSel, rectMaxSel, selOutline, 0.0f, 0, 2.0f);
                                }
                            }
                        }

                        if (hoveredIdxInRow >= 0)
                        {
                            int const byteIndex = static_cast<int>(base + static_cast<size_t>(hoveredIdxInRow));

                            if (byteIndex != selectedByteIndex)
                            {
                                float pxHov = std::floor(basePos.x + static_cast<float>(hoveredIdxInRow) * step + 0.5f);
                                ImVec2 rectMinH(pxHov, basePos.y);
                                ImVec2 rectMaxH(pxHov + (2.0f * chWLocal), basePos.y + lineH);
                                drawList->AddRect(rectMinH, rectMaxH, hovOutline, 0.0f, 0, 1.5f);
                            }
                        }

                        for (size_t i = 0; i < static_cast<size_t>(bytesPerRow); ++i)
                        {
                            char buf[3];

                            if (base + i < rowEnd)
                            {
                                snprintf(buf, sizeof(buf), "%02X", static_cast<unsigned>((*data)[base + i]));
                            }
                            else
                            {
                                buf[0] = ' ';
                                buf[1] = ' ';
                                buf[2] = '\0';
                            }

                            float px = std::floor(basePos.x + static_cast<float>(i) * step + 0.5f);
                            ImVec2 p = ImVec2(px, basePos.y);
                            drawList->AddText(p, col, buf);
                        }

                        if (ImGui::beginPopup("HexRowCtx"))
                        {
                            String copyShortcut;
                            String selectAllShortcut;
                            if (auto* keybindingService = MOSAIC_SERVICE(UI::KeybindingService))
                            {
                                copyShortcut = keybindingService->getBindingLabel("edit.copy");
                                selectAllShortcut = keybindingService->getBindingLabel("edit.selectAll");
                            }
                            
                            if (ImGui::menuItem("Copy", StringView{copyShortcut}))
                            {
                                int selA = (selectionStart >= 0) ? selectionStart : selectedByteIndex;
                                int selB = (selectionEnd >= 0) ? selectionEnd : selectedByteIndex;
                                
                                if (selA > selB)
                                {
                                    std::swap(selA, selB);
                                }
                                
                                if (selA >= 0 && selB >= 0 && static_cast<size_t>(selB) < data->getCount())
                                {
                                    String result;
                                    for (int i = selA; i <= selB; ++i)
                                    {
                                        if (i > selA)
                                        {
                                            result.append(' ');
                                        }
                                        char buf[8];
                                        snprintf(buf, sizeof(buf), "%02X", static_cast<unsigned>((*data)[static_cast<size_t>(i)]));
                                        result.append(buf);
                                    }
                                    
                                    if (auto* service = MOSAIC_SERVICE(SystemService))
                                    {
                                        service->copyToClipboard(result);
                                    }
                                }
                            }
                            
                            if (ImGui::menuItem("Select All", StringView{selectAllShortcut}))
                            {
                                if (data != nullptr && data->getCount() > 0)
                                {
                                    selectionStart = 0;
                                    selectionEnd = static_cast<int>(data->getCount()) - 1;
                                    selectedByteIndex = 0;
                                }
                            }

                            ImGui::endPopup();
                        }

                        ImGui::popID();
                    }

                    if (showAscii)
                    {
                        ImGui::tableSetColumnIndex(column++);

                        ImDrawList* drawList = ImGui::GetWindowDrawList();
                        ImVec2 basePos = ImGui::GetCursorScreenPos();
                        ImVec2 origPos = basePos;

                        float const chWLocal = ImGui::measureText("0").x;
                        ImGuiStyle const& styleLocal3 = ImGui::getStyle();
                        float const cpLocal = styleLocal3.CellPadding.x * 2.0f;
                        float const step = chWLocal;
                        float const lineH = ImGui::GetTextLineHeight();
                        ImU32 const col = ImGui::getColorU32(ImGui::Color::Text);
                        ImU32 const selFill = ImGui::getColorU32(ImGui::Color::Header);
                        ImU32 const selOutline = ImGui::getColorU32(ImGui::Color::Border);
                        ImU32 const hovOutline = ImGui::getColorU32(ImGui::Color::HeaderHovered);

                        ImGui::pushID(row + 1731);
                        ImGui::setCursorScreenPos(origPos);
                        float const asciiRegionW = (bytesPerRow * chWLocal) + cpLocal;

                        if (ImGui::invisibleButton("##ascRow", ImVec2(asciiRegionW, lineH)))
                        {
                            ImVec2 mp = ImGui::GetIO().MousePos;
                            float relX = mp.x - basePos.x;
                            int idxInRow = static_cast<int>(std::floor(relX / step));

                            if (idxInRow >= 0 && idxInRow < bytesPerRow && (base + static_cast<size_t>(idxInRow)) < rowEnd)
                            {
                                selectedByteIndex = static_cast<int>(base + static_cast<size_t>(idxInRow));
                                selectionSource = SelectionSource::Ascii;
                                ImGuiIO& io = ImGui::GetIO();
                                if (!io.KeyShift && !io.KeyCtrl && !io.KeySuper && !io.KeyAlt)
                                {
                                    selectionStart = selectedByteIndex;
                                    selectionEnd = selectedByteIndex;
                                }
                            }
                        }

                        if (ImGui::isItemClicked(ImGui::MouseButton::Right))
                        {
                            ImVec2 mp = ImGui::GetIO().MousePos;
                            float relX = mp.x - basePos.x;
                            int idxInRow = static_cast<int>(std::floor(relX / step));
                            if (idxInRow >= 0 && idxInRow < bytesPerRow && (base + static_cast<size_t>(idxInRow)) < rowEnd)
                            {
                                hoveredByteIndex = static_cast<int>(base + static_cast<size_t>(idxInRow));
                                hoveredSource = SelectionSource::Ascii;
                                ImGui::openPopup("AsciiRowCtx");
                            }
                        }

                        int hoveredAsciiIdxInRow = -1;
                        if (ImGui::isItemHovered())
                        {
                            ImVec2 mp = ImGui::GetIO().MousePos;
                            float relX = mp.x - basePos.x;
                            int idxInRow = static_cast<int>(std::floor(relX / step));

                            if (idxInRow >= 0 && idxInRow < bytesPerRow && (base + static_cast<size_t>(idxInRow)) < rowEnd)
                            {
                                hoveredAsciiIdxInRow = idxInRow;
                                int const byteIndex = static_cast<int>(base + static_cast<size_t>(idxInRow));
                                hoveredByteIndex = byteIndex;
                                hoveredSource = SelectionSource::Ascii;
                                if (ImGui::isMouseClicked(ImGui::MouseButton::Left))
                                {
                                    ImGuiIO& io = ImGui::GetIO();
                                    if (io.KeyShift)
                                    {
                                        if (selectionStart < 0)
                                        {
                                            selectionStart = (selectedByteIndex >= 0) ? selectedByteIndex : byteIndex;
                                        }

                                        selectionEnd = byteIndex;
                                    }
                                    else
                                    {
                                        selectionStart = byteIndex;
                                        selectionEnd = byteIndex;
                                    }

                                    selectedByteIndex = byteIndex;
                                    selectionSource = SelectionSource::Ascii;
                                    selectingWithMouse = true;
                                }
                                else if (ImGui::isMouseDown(ImGui::MouseButton::Left) && selectingWithMouse)
                                {
                                    selectionEnd = byteIndex;
                                    selectedByteIndex = byteIndex;
                                    selectionSource = SelectionSource::Ascii;
                                }
                            }
                        }

                        // Extend selection while holding LMB across rows within ASCII column bounds
                        if (selectingWithMouse && ImGui::isMouseDown(ImGui::MouseButton::Left))
                        {
                            ImVec2 mp = ImGui::GetIO().MousePos;

                            float const rowTop = basePos.y;
                            float const rowBottom = basePos.y + lineH;
                            float const colLeft = basePos.x;
                            float const colRight = basePos.x + ((bytesPerRow * chWLocal) + cpLocal);

                            if (mp.y >= rowTop && mp.y < rowBottom && mp.x >= colLeft && mp.x < colRight)
                            {
                                float relX = mp.x - basePos.x;
                                int idxInRow = static_cast<int>(std::floor(relX / step));
                                idxInRow = std::max(0, std::min(idxInRow, bytesPerRow - 1));
                                size_t maxIdx = rowEnd > base ? (rowEnd - base) : 0;
                                if (maxIdx > 0)
                                {
                                    if (static_cast<size_t>(idxInRow) >= maxIdx)
                                    {
                                        idxInRow = static_cast<int>(maxIdx) - 1;
                                    }

                                    int bi = static_cast<int>(base + static_cast<size_t>(idxInRow));
                                    selectionEnd = bi;
                                    selectedByteIndex = bi;
                                    selectionSource = SelectionSource::Ascii;
                                }
                            }
                        }

                        if (selectingWithMouse && ImGui::isMouseReleased(ImGui::MouseButton::Left))
                        {
                            selectingWithMouse = false;
                        }

                        {
                            int selA = (selectionStart >= 0) ? selectionStart : selectedByteIndex;
                            int selB = (selectionEnd >= 0) ? selectionEnd : selectedByteIndex;

                            if (selA >= 0 && selB >= 0)
                            {
                                if (selA > selB)
                                {
                                    std::swap(selA, selB);
                                }

                                int rowStart = static_cast<int>(base);
                                int rowStop = static_cast<int>(rowEnd) - 1;
                                int s = std::max(selA, rowStart);
                                int e = std::min(selB, rowStop);

                                for (int bi = s; bi <= e; ++bi)
                                {
                                    int idxInRow2 = bi - rowStart;
                                    float pxSel = std::floor(basePos.x + static_cast<float>(idxInRow2) * step + 0.5f);

                                    ImVec2 rectMinSel(pxSel, basePos.y);
                                    ImVec2 rectMaxSel(pxSel + chWLocal, basePos.y + lineH);

                                    drawList->AddRectFilled(rectMinSel, rectMaxSel, selFill);
                                    drawList->AddRect(rectMinSel, rectMaxSel, selOutline, 0.0f, 0, 2.0f);
                                }
                            }
                        }

                        if (hoveredAsciiIdxInRow >= 0)
                        {
                            int const byteIndex = static_cast<int>(base + static_cast<size_t>(hoveredAsciiIdxInRow));

                            if (byteIndex != selectedByteIndex)
                            {
                                float pxHov = std::floor(basePos.x + static_cast<float>(hoveredAsciiIdxInRow) * step + 0.5f);

                                ImVec2 rectMinH(pxHov, basePos.y);
                                ImVec2 rectMaxH(pxHov + chWLocal, basePos.y + lineH);

                                drawList->AddRect(rectMinH, rectMaxH, hovOutline, 0.0f, 0, 1.5f);
                            }
                        }

                        for (size_t i = 0; i < static_cast<size_t>(bytesPerRow); ++i)
                        {
                            char c = ' ';
                            bool const inRange = (base + i) < rowEnd;

                            if (inRange)
                            {
                                c = toPrintable((*data)[base + i]);
                            }

                            float px = std::floor(basePos.x + static_cast<float>(i) * step + 0.5f);
                            ImVec2 p = ImVec2(px, basePos.y);
                            char buf[2] = {c, '\0'};
                            drawList->AddText(p, col, buf);
                        }

                        if (ImGui::beginPopup("AsciiRowCtx"))
                        {
                            String copyShortcut;
                            String selectAllShortcut;
                            if (auto* keybindingService = MOSAIC_SERVICE(UI::KeybindingService))
                            {
                                copyShortcut = keybindingService->getBindingLabel("edit.copy");
                                selectAllShortcut = keybindingService->getBindingLabel("edit.selectAll");
                            }
                            
                            if (ImGui::menuItem("Copy", StringView{copyShortcut}))
                            {
                                int selA = (selectionStart >= 0) ? selectionStart : selectedByteIndex;
                                int selB = (selectionEnd >= 0) ? selectionEnd : selectedByteIndex;
                                
                                if (selA > selB)
                                {
                                    std::swap(selA, selB);
                                }
                                
                                if (selA >= 0 && selB >= 0 && static_cast<size_t>(selB) < data->getCount())
                                {
                                    String result;
                                    for (int i = selA; i <= selB; ++i)
                                    {
                                        result.append(toPrintable((*data)[static_cast<size_t>(i)]));
                                    }
                                    
                                    if (auto* service = MOSAIC_SERVICE(SystemService))
                                    {
                                        service->copyToClipboard(result);
                                    }
                                }
                            }
                            
                            if (ImGui::menuItem("Select All", StringView{selectAllShortcut}))
                            {
                                if (data != nullptr && data->getCount() > 0)
                                {
                                    selectionStart = 0;
                                    selectionEnd = static_cast<int>(data->getCount()) - 1;
                                    selectedByteIndex = 0;
                                }
                            }

                            ImGui::endPopup();
                        }

                        ImGui::popID();
                    }
                }
            }

            clipper.End();
            ImGui::endTable();
        }
    }

    // Helpers (copied from HexView)
    char HexWidget::toPrintable(unsigned char c)
    {
        return (c >= 32 && c < 127) ? static_cast<char>(c) : '.';
    }
    uint16_t HexWidget::readU16(Vector<uint8> const& b, size_t i, bool little)
    {
        if (i + 1 >= b.getCount())
        {
            return 0;
        }
        Ark::Collections::Slice<uint8 const> const bytes(b.asPointer(), b.getCount());
        return little ? Ark::ByteSwap::loadUInt16LE(bytes.subslice(i)) : Ark::ByteSwap::loadUInt16BE(bytes.subslice(i));
    }

    uint32 HexWidget::readU24(Vector<uint8> const& b, size_t i, bool little)
    {
        if (i + 2 >= b.getCount())
        {
            return 0;
        }
        uint8 const* ptr = b.asPointer() + i;
        if (little)
        {
            return static_cast<uint32>(ptr[0]) | 
                   (static_cast<uint32>(ptr[1]) << 8) | 
                   (static_cast<uint32>(ptr[2]) << 16);
        }
        else
        {
            return (static_cast<uint32>(ptr[0]) << 16) | 
                   (static_cast<uint32>(ptr[1]) << 8) | 
                   static_cast<uint32>(ptr[2]);
        }
    }

    uint32 HexWidget::readU32(Vector<uint8> const& b, size_t i, bool little)
    {
        if (i + 3 >= b.getCount())
        {
            return 0;
        }
        Ark::Collections::Slice<uint8 const> const bytes(b.asPointer(), b.getCount());
        return little ? Ark::ByteSwap::loadUInt32LE(bytes.subslice(i)) : Ark::ByteSwap::loadUInt32BE(bytes.subslice(i));
    }

    uint64 HexWidget::readU64(Vector<uint8> const& b, size_t i, bool little)
    {
        if (i + 7 >= b.getCount())
        {
            return 0;
        }
        Ark::Collections::Slice<uint8 const> const bytes(b.asPointer(), b.getCount());
        return little ? Ark::ByteSwap::loadUInt64LE(bytes.subslice(i)) : Ark::ByteSwap::loadUInt64BE(bytes.subslice(i));
    }
    int16_t HexWidget::toI16(uint16_t v)
    {
        return static_cast<int16_t>(v);
    }
    int32 HexWidget::toI24(uint32 v)
    {
        v &= 0x00FFFFFFu;
        if (v & 0x00800000u)
            v |= 0xFF000000u;
        return static_cast<int32>(v);
    }
    int32 HexWidget::toI32(uint32 v)
    {
        return static_cast<int32>(v);
    }
    int64 HexWidget::toI64(uint64 v)
    {
        return static_cast<int64>(v);
    }
    float HexWidget::decodeFloat16(uint16_t bits)
    {
        uint32 sign = (bits & 0x8000u) << 16;
        uint32 exp = (bits & 0x7C00u) >> 10;
        uint32 frac = (bits & 0x03FFu);
        uint32 out;
        if (exp == 0)
        {
            if (frac == 0)
            {
                out = sign;
            }
            else
            {
                exp = 127 - 15 + 1;
                while ((frac & 0x0400u) == 0)
                {
                    frac <<= 1;
                    --exp;
                }
                frac &= 0x03FFu;
                out = sign | (exp << 23) | (frac << 13);
            }
        }
        else if (exp == 0x1Fu)
        {
            out = sign | 0x7F800000u | (frac << 13);
        }
        else
        {
            exp = exp + (127 - 15);
            out = sign | (exp << 23) | (frac << 13);
        }
        float f;
        std::memcpy(&f, &out, sizeof(f));
        return f;
    }
    float HexWidget::decodeBFloat16(uint16_t bits)
    {
        uint32 out = static_cast<uint32>(bits) << 16;
        float f;
        std::memcpy(&f, &out, sizeof(f));
        return f;
    }
    bool HexWidget::decodeULEB128(Vector<uint8> const& b, size_t i, uint64& v, size_t& n)
    {
        v = 0;
        n = 0;
        uint64 value = 0;
        int shift = 0;
        for (size_t k = i; k < b.getCount() && n < 10; ++k)
        {
            uint8 byte = b[k];
            value |= static_cast<uint64>(byte & 0x7Fu) << shift;
            ++n;
            if ((byte & 0x80u) == 0)
            {
                v = value;
                return true;
            }
            shift += 7;
        }
        return false;
    }
    bool HexWidget::decodeSLEB128(Vector<uint8> const& b, size_t i, int64& v, size_t& n)
    {
        v = 0;
        n = 0;
        int64 value = 0;
        int shift = 0;
        uint8 byte = 0;
        for (size_t k = i; k < b.getCount() && n < 10; ++k)
        {
            byte = b[k];
            value |= static_cast<int64>(byte & 0x7Fu) << shift;
            ++n;
            shift += 7;
            if ((byte & 0x80u) == 0)
                break;
        }

        if (n == 0)
            return false;
        if (shift < 64 && (byte & 0x40u))
            value |= -((int64)1 << shift);
        v = value;
        return true;
    }
    String HexWidget::toBinaryString(uint64 v, int bits)
    {
        String s;
        s.reserve(static_cast<size_t>(bits));
        for (int i = bits - 1; i >= 0; --i)
        {
            s.append(((v >> i) & 1ull) ? '1' : '0');
        }
        return s;
    }
    String HexWidget::asciiString(Vector<uint8> const& b, size_t i, size_t maxLen)
    {
        if (i >= b.getCount())
        {
            return String("-");
        }
        String out;
        out.reserve(maxLen);
        for (size_t k = 0; k < maxLen && i + k < b.getCount(); ++k)
        {
            out.append(toPrintable(b[i + k]));
        }
        return out;
    }
    String HexWidget::utf8First(Vector<uint8> const& b, size_t i)
    {
        if (i >= b.getCount())
        {
            return String("-");
        }

        uint8 b0 = b[i];
        size_t need = 1;

        if ((b0 & 0x80u) == 0x00u)
        {
            need = 1;
        }
        else if ((b0 & 0xE0u) == 0xC0u)
        {
            need = 2;
        }
        else if ((b0 & 0xF0u) == 0xE0u)
        {
            need = 3;
        }
        else if ((b0 & 0xF8u) == 0xF0u)
        {
            need = 4;
        }
        else
        {
            return String("-");
        }

        if (i + need > b.getCount())
        {
            return String("-");
        }

        for (size_t k = 1; k < need; ++k)
        {
            if ((b[i + k] & 0xC0u) != 0x80u)
            {
                return String("-");
            }
        }

        return String(reinterpret_cast<char const*>(&b[i]), reinterpret_cast<char const*>(&b[i]) + static_cast<ptrdiff_t>(need));
    }
    String HexWidget::utf16First(Vector<uint8> const& b, size_t i, bool little)
    {
        if (i + 1 >= b.getCount())
            return String("-");
        uint16_t w1 = readU16(b, i, little);
        char utf8[5] = {0, 0, 0, 0, 0};
        uint32 cp = 0;
        if (w1 >= 0xD800 && w1 <= 0xDBFF)
        {
            if (i + 3 >= b.getCount())
            {
                return String("-");
            }

            uint16_t w2 = readU16(b, i + 2, little);

            if (w2 < 0xDC00 || w2 > 0xDFFF)
            {
                return String("-");
            }

            cp = 0x10000u + (((static_cast<uint32>(w1) - 0xD800u) << 10) | (static_cast<uint32>(w2) - 0xDC00u));
        }
        else if (w1 >= 0xDC00 && w1 <= 0xDFFF)
        {
            return String("-");
        }
        else
        {
            cp = w1;
        }

        if (cp <= 0x7F)
        {
            utf8[0] = static_cast<char>(cp);
            return String(utf8, utf8 + 1);
        }
        else if (cp <= 0x7FF)
        {
            utf8[0] = static_cast<char>(0xC0 | ((cp >> 6) & 0x1F));
            utf8[1] = static_cast<char>(0x80 | (cp & 0x3F));
            return String(utf8, utf8 + 2);
        }
        else if (cp <= 0xFFFF)
        {
            utf8[0] = static_cast<char>(0xE0 | ((cp >> 12) & 0x0F));
            utf8[1] = static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            utf8[2] = static_cast<char>(0x80 | (cp & 0x3F));
            return String(utf8, utf8 + 3);
        }
        else
        {
            utf8[0] = static_cast<char>(0xF0 | ((cp >> 18) & 0x07));
            utf8[1] = static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
            utf8[2] = static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            utf8[3] = static_cast<char>(0x80 | (cp & 0x3F));
            return String(utf8, utf8 + 4);
        }
    }
}
