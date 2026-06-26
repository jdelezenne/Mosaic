#include "HexView.hpp"

#include "Mosaic/Data/DataService.hpp"
#include "Mosaic/Data/Decoder.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/Common.hpp"
#include "Mosaic/UI/KeybindingService.hpp"
#include "Mosaic/UI/Utilities.hpp"

#include <GLFW/glfw3.h>

namespace Mosaic
{
    bool HexView::initialize()
    {
        return true;
    }

    void HexView::finalize()
    {
    }

    HexView::HexView()
        : DocumentView(UI::ViewLayoutFlags::ToolBar | UI::ViewLayoutFlags::StatusBar)
    {
    }

    void HexView::renderToolBar()
    {
        ImGui::checkbox("Offsets", &hexWidget.showOffsets);
        ImGui::sameLine();

        if (hexWidget.stretchToFit)
        {
            ImGui::beginDisabled();
        }

        constexpr int MinBytesPerRow = 8;
        constexpr int MaxBytesPerRow = 128;
        
        ImGui::setNextItemWidth(160);
        ImGui::SliderInt("Bytes/Row", &hexWidget.bytesPerRow, MinBytesPerRow, MaxBytesPerRow);

        if (hexWidget.stretchToFit)
        {
            ImGui::endDisabled();
        }
        ImGui::sameLine();

        ImGui::checkbox("ASCII", &hexWidget.showAscii);
        ImGui::sameLine();

        UI::togglePushButton("$(arrow-swap)##Stretch", &hexWidget.stretchToFit);

        if (ImGui::isItemHovered())
        {
            ImGui::setTooltip("Stretch");
        }
        ImGui::sameLine();

        ImGui::checkbox("Inspector", &inspectorVisible);
    }

    void HexView::renderStatusBar()
    {
        Vector<uint8> const* data = hexWidget.getData();
        if (data != nullptr)
        {
            ImGui::textFormat("{} bytes", data->getCount());
        }
    }

    void HexView::renderContent()
    {
        float const totalW = ImGui::getContentSize().x;
        float leftW = totalW;
        if (inspectorVisible)
        {
            leftW = std::max(50.0f, totalW - splitterWidth - inspectorWidth);
        }

        ImGui::beginChild("HexView:HexLeftPane", ImVec2(leftW, 0), ImGui::ChildFlags::None, ImGui::WindowFlags::None);
        hexWidget.render("HexView");
        ImGui::endChild();

        if (inspectorVisible)
        {
            ImGui::sameLine();
            ImGui::setCursorPosX(ImGui::getCursorPosX() - ImGui::getStyle().ItemSpacing.x);

            ImGui::button("##splitter", ImVec2(splitterWidth, -1));
            if (ImGui::isItemActive())
            {
                float const delta = ImGui::GetIO().MouseDelta.x;
                inspectorWidth = std::max(100.0f, std::min(inspectorWidth - delta, totalW - 100.0f));
            }
            if (ImGui::isItemHovered())
            {
                ImGui::setMouseCursor(ImGui::MouseCursor::ResizeEW);
            }

            ImGui::sameLine();
            ImGui::setCursorPosX(ImGui::getCursorPosX() - ImGui::getStyle().ItemSpacing.x);

            ImGui::beginChild("HexView:InspectorPane", ImVec2(0, 0), ImGui::ChildFlags::None, ImGui::WindowFlags::None);
            renderInspector();
            ImGui::endChild();
        }
    }

    bool HexView::load()
    {
        auto& dataService = getService<Data::DataService>();

        auto decoderOption = dataService.getResourceDecoder(getResourceId());
        if (!decoderOption.hasValue())
        {
            return false;
        }

        Data::Decoder* decoderBase = decoderOption.getValue();
        if (decoderBase == nullptr)
        {
            return false;
        }

        decoder = dynamic_cast<BinaryDecoder*>(decoderBase);
        if (decoder == nullptr)
        {
            return false;
        }

        isLargeFile = decoder->isLargeFileMode();
        fileSize = decoder->getFileSize();

        if (isLargeFile)
        {
            updateViewBuffer(0);
            hexWidget.setData(&viewBuffer);
        }
        else
        {
            auto const* bytes = decoder->getBytes();
            if (bytes != nullptr)
            {
                hexWidget.setData(bytes);
            }
            else
            {
                return false;
            }
        }

        return true;
    }

    void HexView::updateViewBuffer(int64 offset)
    {
        if (!isLargeFile || decoder == nullptr)
        {
            return;
        }

        if (offset < 0)
        {
            offset = 0;
        }

        if (offset >= fileSize)
        {
            offset = std::max<int64>(0, fileSize - static_cast<int64>(viewBufferSize));
        }

        currentViewOffset = offset;

        viewBuffer.resize(viewBufferSize);
        usize const bytesRead = decoder->readChunk(offset, viewBuffer.asMutablePointer(), viewBufferSize);
        viewBuffer.resize(bytesRead);
    }

    void HexView::onKeyPressed(int key, int mods)
    {
        if (mods & UI::PrimaryMod)
        {
            if (key == GLFW_KEY_C)
            {
                hexWidget.copySelectionAsHex();
            }
            else if (key == GLFW_KEY_A)
            {
                hexWidget.selectAll();
            }
        }
    }

    void HexView::renderInspector()
    {
        ImGui::text("Data Inspector");
        {
            ImGui::pushID("InspectorToolbar");
            ImGui::text("Endianness");
            ImGui::sameLine();

            bool little = hexWidget.getLittleEndian();
            int endianIdx = little ? 0 : 1;
            ImGui::setNextItemWidth(120);

            if (ImGui::combo("##Endianness", &endianIdx, "Little\0Big\0\0"))
            {
                hexWidget.setLittleEndian(endianIdx == 0);
            }

            ImGui::popID();
        }

        ImGui::separator();

        Vector<uint8> const* data = hexWidget.getData();
        int selectedByteIndex = hexWidget.getSelectedByteIndex();

        if (data == nullptr || selectedByteIndex < 0 || static_cast<usize>(selectedByteIndex) >= data->getCount())
        {
            ImGui::text("No selection");
            return;
        }

        usize const idx = static_cast<usize>(selectedByteIndex);
        bool const little = hexWidget.getLittleEndian();

        inspectorHasFocus = ImGui::isWindowFocused(ImGui::FocusedFlags::ChildWindows);
        inspectorRows.removeAll();

        auto printRow = [this](char const* type, String const& value)
        {
            ImGui::tableNextRow();
            ImGui::tableSetColumnIndex(0);
            int const rowIndex = ImGui::TableGetRowIndex();
            ImGui::pushID(rowIndex);

            ImGui::SelectableFlags flags = ImGui::SelectableFlags::SpanAllColumns | ImGui::SelectableFlags::AllowDoubleClick | ImGui::SelectableFlags::AllowOverlap;
            if (ImGui::selectable(type, inspectorSelectedRow == rowIndex, flags))
            {
                inspectorSelectedRow = rowIndex;
            }

            if (ImGui::beginPopupContextItem("InspectorTypeCtx"))
            {
                inspectorSelectedRow = rowIndex;

                String shortcut;
                if (auto* keybindingService = MOSAIC_SERVICE(UI::KeybindingService))
                {
                    shortcut = keybindingService->getBindingLabel("edit.copy");
                }
                if (ImGui::menuItem("Copy", shortcut))
                {
                    if (auto* service = MOSAIC_SERVICE(SystemService))
                    {
                        service->copyToClipboard(value);
                    }
                }

                ImGui::endPopup();
            }

            ImGui::tableSetColumnIndex(1);
            ImGui::text(value);

            if (ImGui::beginPopupContextItem("InspectorValueCtx"))
            {
                inspectorSelectedRow = rowIndex;
                String shortcut;
                if (auto* keybindingService = MOSAIC_SERVICE(UI::KeybindingService))
                {
                    shortcut = keybindingService->getBindingLabel("edit.copy");
                }
                if (ImGui::menuItem("Copy", shortcut))
                {
                    if (auto* service = MOSAIC_SERVICE(SystemService))
                    {
                        service->copyToClipboard(value);
                    }
                }

                ImGui::endPopup();
            }

            ImGui::popID();
        };

        if (ImGui::beginTable("InspectorTable", 2, ImGui::TableFlags::SizingStretchProp | ImGui::TableFlags::RowBg | ImGui::TableFlags::BordersInnerV | ImGui::TableFlags::NoSavedSettings))
        {
            ImGui::tableSetupColumn("Type", ImGui::TableColumnFlags::WidthFixed, 120.0f);
            ImGui::tableSetupColumn("Value", ImGui::TableColumnFlags::WidthStretch);
            ImGui::tableHeadersRow();

            {
                char buf[64];

                snprintf(buf, sizeof(buf), "%s", UI::HexWidget::toBinaryString((*data)[idx], 8).asPointer());
                printRow("binary", String(buf));

                snprintf(buf, sizeof(buf), "0%03o", static_cast<unsigned>((*data)[idx]));
                printRow("octal", buf);
            }

            {
                char buf[64];

                snprintf(buf, sizeof(buf), "%u", static_cast<unsigned>((*data)[idx]));
                printRow("uint8", buf);

                snprintf(buf, sizeof(buf), "%d", static_cast<int>(static_cast<int8>((*data)[idx])));
                printRow("int8", buf);
                if (idx + 1 < data->getCount())
                {
                    uint16 u16 = UI::HexWidget::readU16(*data, idx, little);

                    snprintf(buf, sizeof(buf), "%u", static_cast<unsigned>(u16));
                    printRow("uint16", buf);

                    snprintf(buf, sizeof(buf), "%d", static_cast<int>(UI::HexWidget::toI16(u16)));
                    printRow("int16", buf);
                }
                else
                {
                    printRow("uint16", "-");
                    printRow("int16", "-");
                }

                if (idx + 2 < data->getCount())
                {
                    uint32 u24 = UI::HexWidget::readU24(*data, idx, little);

                    snprintf(buf, sizeof(buf), "%u", u24);
                    printRow("uint24", buf);

                    snprintf(buf, sizeof(buf), "%d", UI::HexWidget::toI24(u24));
                    printRow("int24", buf);
                }
                else
                {
                    printRow("uint24", "-");
                    printRow("int24", "-");
                }

                if (idx + 3 < data->getCount())
                {
                    uint32 u32 = UI::HexWidget::readU32(*data, idx, little);

                    snprintf(buf, sizeof(buf), "%u", u32);
                    printRow("uint32", buf);

                    snprintf(buf, sizeof(buf), "%d", UI::HexWidget::toI32(u32));
                    printRow("int32", buf);
                }
                else
                {
                    printRow("uint32", "-");
                    printRow("int32", "-");
                }

                if (idx + 7 < data->getCount())
                {
                    uint64 u64 = UI::HexWidget::readU64(*data, idx, little);

                    snprintf(buf, sizeof(buf), "%llu", static_cast<uint64>(u64));
                    printRow("uint64", buf);

                    snprintf(buf, sizeof(buf), "%lld", static_cast<long long>(UI::HexWidget::toI64(u64)));
                    printRow("int64", buf);
                }
                else
                {
                    printRow("uint64", "-");
                    printRow("int64", "-");
                }
            }

            {
                char buf[128];
                uint64 uleb = 0;
                usize used = 0;
                if (UI::HexWidget::decodeULEB128(*data, idx, uleb, used))
                {
                    snprintf(buf, sizeof(buf), "%llu", static_cast<uint64>(uleb));
                    printRow("ULEB128", buf);
                }
                else
                {
                    printRow("ULEB128", "-");
                }

                int64 sleb = 0;
                used = 0;
                if (UI::HexWidget::decodeSLEB128(*data, idx, sleb, used))
                {
                    snprintf(buf, sizeof(buf), "%lld", static_cast<long long>(sleb));
                    printRow("SLEB128", buf);
                }
                else
                {
                    printRow("SLEB128", "-");
                }
            }

            {
                char buf[128];
                if (idx + 1 < data->getCount())
                {
                    uint16 bits = UI::HexWidget::readU16(*data, idx, little);
                    float f16 = UI::HexWidget::decodeFloat16(bits);
                    snprintf(buf, sizeof(buf), "%.*g", 15, static_cast<double>(f16));
                    printRow("float16", buf);
                    float bf16 = UI::HexWidget::decodeBFloat16(bits);
                    snprintf(buf, sizeof(buf), "%.*g", 15, static_cast<double>(bf16));
                    printRow("bfloat16", buf);
                }
                else
                {
                    printRow("float16", "-");
                    printRow("bfloat16", "-");
                }
                if (idx + 3 < data->getCount())
                {
                    uint32 u32 = UI::HexWidget::readU32(*data, idx, little);
                    float f32 = 0.0f;
                    std::memcpy(&f32, &u32, sizeof(f32));
                    snprintf(buf, sizeof(buf), "%.*g", 9, static_cast<double>(f32));
                    printRow("float32", buf);
                }
                else
                {
                    printRow("float32", "-");
                }
                if (idx + 7 < data->getCount())
                {
                    uint64 u64 = UI::HexWidget::readU64(*data, idx, little);
                    double f64 = 0.0;
                    std::memcpy(&f64, &u64, sizeof(f64));
                    snprintf(buf, sizeof(buf), "%.*g", 17, f64);
                    printRow("float64", buf);
                }
                else
                {
                    printRow("float64", "-");
                }
            }

            printRow("ASCII", UI::HexWidget::asciiString(*data, idx, 1));
            printRow("UTF-8", UI::HexWidget::utf8First(*data, idx));
            printRow("UTF-16", UI::HexWidget::utf16First(*data, idx, little));

            ImGui::endTable();
        }
    }
}
