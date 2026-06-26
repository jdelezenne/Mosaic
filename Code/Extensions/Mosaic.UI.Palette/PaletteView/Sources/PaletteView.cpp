#include "PaletteView.hpp"

#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Data/DataService.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/UI/ColorConversion.hpp"

namespace Mosaic
{
    PaletteView::PaletteView()
        : DocumentView(UI::ViewLayoutFlags::ToolBar | UI::ViewLayoutFlags::StatusBar)
        , systemService(getService<SystemService>())
    {
    }

    PaletteView::~PaletteView()
    {
    }

    bool PaletteView::load()
    {
        loadPalette();
        loadSettings();
        return loaded;
    }

    void PaletteView::onActivate()
    {
        if (!settingsLoaded)
        {
            loadSettings();
        }
    }

    void PaletteView::loadSettings()
    {
        defaultColorSize = static_cast<float>(ExtensionSettings::get<int>("colorSize"));
        colorSize = defaultColorSize;
        showBorders = ExtensionSettings::get<bool>("showBorders");
        colorsPerRow = static_cast<usize>(ExtensionSettings::get<int>("colorsPerRow"));
        
        String layoutModeStr = ExtensionSettings::get<String>("layoutMode");
        if (layoutModeStr == "Fixed")
        {
            layoutMode = LayoutMode::Fixed;
        }
        else if (layoutModeStr == "Square")
        {
            layoutMode = LayoutMode::Square;
        }
        else
        {
            layoutMode = LayoutMode::Fill;
        }
        
        borderColor = ExtensionSettings::get<Color>("borderColor");
        selectionBorderColor = ExtensionSettings::get<Color>("selectionBorderColor");
        
        settingsLoaded = true;
    }

    void PaletteView::loadPalette()
    {
        auto& dataService = getService<Data::DataService>();
        
        auto decoderOption = dataService.getResourceDecoder(getResourceId());
        if (!decoderOption.hasValue())
        {
            MOSAIC_LOG_ERROR("PaletteView", "Failed to get decoder");
            loaded = false;
            return;
        }

        Data::Decoder* decoder = decoderOption.getValue();
        if (decoder == nullptr)
        {
            MOSAIC_LOG_ERROR("PaletteView", "Decoder is null");
            loaded = false;
            return;
        }

        void const* data = decoder->getData();
        if (data == nullptr)
        {
            MOSAIC_LOG_ERROR("PaletteView", "Decoder data is null");
            loaded = false;
            return;
        }

        TypeId const typeId = decoder->getTypeId();
        if (typeId != MOSAIC_TYPE_ID(Data::Palette))
        {
            MOSAIC_LOG_ERROR("PaletteView", "Unexpected type ID");
            loaded = false;
            return;
        }

        palette = *static_cast<Data::Palette const*>(data);
        loaded = palette.isValid();

        if (loaded)
        {
            MOSAIC_LOG_DEBUG("PaletteView", "Loaded palette with {} colors", palette.colorCount);
        }
    }

    void PaletteView::renderToolBar()
    {
        ImGui::pushStyleVar(ImGui::StyleVar::ItemSpacing, ImVec2(4.0f, 4.0f));
        ImGui::pushStyleVar(ImGui::StyleVar::FramePadding, ImVec2(8.0f, 4.0f));

        if (ImGui::button("$(zoom-in)"))
        {
            zoomIn();
        }
        
        if (ImGui::isItemHovered())
        {
            ImGui::setTooltip("Zoom In");
        }

        ImGui::sameLine();

        if (ImGui::button("$(zoom-out)"))
        {
            zoomOut();
        }
        
        if (ImGui::isItemHovered())
        {
            ImGui::setTooltip("Zoom Out");
        }

        ImGui::sameLine();

        if (ImGui::button("$(arrow-swap)"))
        {
            resetZoom();
        }
        
        if (ImGui::isItemHovered())
        {
            ImGui::setTooltip("Reset Zoom");
        }

        ImGui::sameLine();
        ImGui::separator();
        ImGui::sameLine();

        ImGui::textFormat("{} colors", palette.colorCount);

        ImGui::sameLine();
        
        ImGuiStyle const& style = ImGui::getStyle();
        float const optionsWidth = ImGui::measureText("$(tools) Options").x + style.FramePadding.x * 2.0f;
        float const contentWidth = ImGui::getContentSize().x;
        float const rightStart = contentWidth - optionsWidth - style.FramePadding.x;
        
        ImGui::SetCursorPosX(std::max(ImGui::GetCursorPosX(), rightStart));
        
        optionsDropdown.render(
            (String("PaletteViewOptions_") + getId()).asPointer(),
            []() -> bool
            {
                bool pressed = ImGui::button("$(tools) Options");
                if (ImGui::isItemHovered())
                {
                    ImGui::setTooltip("Palette options");
                }
                return pressed;
            },
            [this]()
            {
                renderOptionsMenu();
            });

        ImGui::popStyleVar(2);
    }

    void PaletteView::renderContent()
    {
        if (!loaded || !palette.isValid())
        {
            ImGui::textColored(ImVec4(1.0f, 0.5f, 0.0f, 1.0f), "No palette loaded");
            return;
        }

        renderPaletteGrid();
    }

    void PaletteView::renderStatusBar()
    {
        ImGui::pushStyleVar(ImGui::StyleVar::ItemSpacing, ImVec2(8.0f, 4.0f));

        if (hasSelection)
        {
            auto color = palette.getColor(selectedColorIndex);
            if (color.hasValue())
            {
                Color const& c = color.getValue();
                
                ImVec2 const swatchSize(16.0f, 16.0f);
                ImVec2 const pos = ImGui::getCursorScreenPos();
                ImDrawList* drawList = ImGui::GetWindowDrawList();
                
                ImU32 const colorU32 = IM_COL32(c.red, c.green, c.blue, c.alpha);
                drawList->AddRectFilled(pos, ImVec2(pos.x + swatchSize.x, pos.y + swatchSize.y), colorU32);
                drawList->AddRect(pos, ImVec2(pos.x + swatchSize.x, pos.y + swatchSize.y), IM_COL32(128, 128, 128, 255));
                
                ImGui::dummy(swatchSize);
                ImGui::sameLine();
                
                ImGui::textFormat("Color #{}: RGB({}, {}, {}) RGBA({}, {}, {}, {}) Hex: {}",
                    selectedColorIndex,
                    c.red, c.green, c.blue,
                    c.red, c.green, c.blue, c.alpha,
                    formatColorHex(c));
            }
        }
        else if (mouseOverPalette)
        {
            auto color = palette.getColor(hoveredColorIndex);
            if (color.hasValue())
            {
                Color const& c = color.getValue();
                ImGui::textFormat("#{}: RGB({}, {}, {})", hoveredColorIndex, c.red, c.green, c.blue);
            }
        }
        else
        {
            ImGui::textFormat("Color size: {}px | {} colors per row", static_cast<int>(colorSize), colorsPerRow);
        }

        ImGui::popStyleVar();
    }

    void PaletteView::renderPaletteGrid()
    {
        ImVec2 const contentSize = ImGui::getContentSize();
        float const availableWidth = contentSize.x - ImGui::getStyle().ScrollbarSize;

        usize actualColorsPerRow = colorsPerRow;
        if (layoutMode == LayoutMode::Fill)
        {
            actualColorsPerRow = calculateColorsPerRow(availableWidth);
        }
        else if (layoutMode == LayoutMode::Square)
        {
            actualColorsPerRow = static_cast<usize>(std::ceil(std::sqrt(static_cast<double>(palette.colorCount))));
        }

        if (actualColorsPerRow == 0)
        {
            actualColorsPerRow = 1;
        }

        ImVec2 const swatchSize = calculateSwatchSize();
        ImVec2 const padding(2.0f, 2.0f);

        ImVec2 const cursorStart = ImGui::getCursorScreenPos();

        mouseOverPalette = false;

        usize const totalColors = palette.colorCount;
        usize const rowCount = (totalColors + actualColorsPerRow - 1) / actualColorsPerRow;

        for (usize row = 0; row < rowCount; ++row)
        {
            for (usize col = 0; col < actualColorsPerRow; ++col)
            {
                usize const index = row * actualColorsPerRow + col;
                if (index >= totalColors)
                {
                    break;
                }

                auto color = palette.getColor(index);
                if (!color.hasValue())
                {
                    continue;
                }

                float const xPos = static_cast<float>(col) * (swatchSize.x + padding.x);
                float const yPos = static_cast<float>(row) * (swatchSize.y + padding.y);
                ImVec2 const pos(cursorStart.x + xPos, cursorStart.y + yPos);

                renderColorSwatch(index, color.getValue(), pos, swatchSize);
            }
        }

        float const totalHeight = static_cast<float>(rowCount) * swatchSize.y + std::max(0.0f, static_cast<float>(rowCount - 1)) * padding.y;
        ImGui::dummy(ImVec2(availableWidth, totalHeight));
    }

    void PaletteView::renderColorSwatch(usize index, Color const& color, ImVec2 const& pos, ImVec2 const& size)
    {
        ImDrawList* drawList = ImGui::GetWindowDrawList();
        ImVec2 const pMax(pos.x + size.x, pos.y + size.y);

        ImU32 const colorU32 = IM_COL32(color.red, color.green, color.blue, color.alpha);
        drawList->AddRectFilled(pos, pMax, colorU32);

        if (showBorders)
        {
            Color const& currentBorderColor = (hasSelection && index == selectedColorIndex) ? selectionBorderColor : borderColor;
            drawList->AddRect(pos, pMax, UI::toImU32(currentBorderColor), 0.0f, 0, 2.0f);
        }

        ImGuiID const itemId = static_cast<ImGuiID>(index + 1);
        ImRect const bb(pos, pMax);
        ImGui::ItemSize(bb);
        ImGui::ItemAdd(bb, itemId);

        if (ImGui::IsItemHovered())
        {
            mouseOverPalette = true;
            hoveredColorIndex = index;

            if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
            {
                selectColor(index);
            }

            if (ImGui::IsMouseClicked(ImGuiMouseButton_Right))
            {
                copyColorToClipboard(color);
            }

            ImGui::setTooltipFormat("#{}: RGB({}, {}, {})\nLeft click: Select\nRight click: Copy",
                index, color.red, color.green, color.blue);
        }
    }

    usize PaletteView::calculateColorsPerRow(float availableWidth) const
    {
        ImVec2 const swatchSize = calculateSwatchSize();
        ImVec2 const padding(2.0f, 2.0f);
        
        float const totalWidth = swatchSize.x + padding.x;
        usize const count = static_cast<usize>(availableWidth / totalWidth);
        
        return count > 0 ? count : 1;
    }

    ImVec2 PaletteView::calculateSwatchSize() const
    {
        return ImVec2(colorSize, colorSize);
    }

    void PaletteView::zoomIn()
    {
        colorSize = std::min(colorSize * 1.5f, 128.0f);
    }

    void PaletteView::zoomOut()
    {
        colorSize = std::max(colorSize / 1.5f, 16.0f);
    }

    void PaletteView::resetZoom()
    {
        colorSize = defaultColorSize;
    }

    void PaletteView::selectColor(usize index)
    {
        selectedColorIndex = index;
        hasSelection = true;
    }

    void PaletteView::copyColorToClipboard(Color const& color)
    {
        String const hexColor = formatColorHex(color);
        systemService.copyToClipboard(hexColor);
        MOSAIC_LOG_DEBUG("PaletteView", "Copied color to clipboard: {}", hexColor);
    }

    String PaletteView::formatColorRGB(Color const& color) const
    {
        return Mosaic::format("rgb({}, {}, {})", color.red, color.green, color.blue);
    }

    String PaletteView::formatColorRGBA(Color const& color) const
    {
        return Mosaic::format("rgba({}, {}, {}, {})", color.red, color.green, color.blue, color.alpha);
    }

    String PaletteView::formatColorHex(Color const& color) const
    {
        if (color.alpha == 255)
        {
            return Mosaic::format("#{:02X}{:02X}{:02X}", color.red, color.green, color.blue);
        }
        
        return Mosaic::format("#{:02X}{:02X}{:02X}{:02X}", color.red, color.green, color.blue, color.alpha);
    }

    void PaletteView::renderOptionsMenu()
    {
        ImGui::text("Layout");
        ImGui::separator();
        
        char const* layoutLabel = "Fill";
        if (layoutMode == LayoutMode::Fixed)
        {
            layoutLabel = "Fixed";
        }
        else if (layoutMode == LayoutMode::Square)
        {
            layoutLabel = "Square Grid";
        }
        
        ImGui::setNextItemWidth(160);
        
        if (ImGui::beginCombo("Layout Mode", layoutLabel))
        {
            bool selFixed = layoutMode == LayoutMode::Fixed;
            if (ImGui::selectable("Fixed", selFixed))
            {
                layoutMode = LayoutMode::Fixed;
                ExtensionSettings::set("layoutMode", String("Fixed"));
            }
            if (ImGui::isItemHovered())
            {
                ImGui::setTooltip("Fixed number of colors per row");
            }

            bool selFill = layoutMode == LayoutMode::Fill;
            if (ImGui::selectable("Fill", selFill))
            {
                layoutMode = LayoutMode::Fill;
                ExtensionSettings::set("layoutMode", String("Fill"));
            }
            if (ImGui::isItemHovered())
            {
                ImGui::setTooltip("Fill available width with wrapping");
            }

            bool selSquare = layoutMode == LayoutMode::Square;
            if (ImGui::selectable("Square Grid", selSquare))
            {
                layoutMode = LayoutMode::Square;
                ExtensionSettings::set("layoutMode", String("Square"));
            }
            if (ImGui::isItemHovered())
            {
                ImGui::setTooltip("Arrange colors in square grid");
            }

            ImGui::endCombo();
        }

        if (layoutMode == LayoutMode::Fixed)
        {
            ImGui::setNextItemWidth(160);
            int colorsPerRowInt = static_cast<int>(colorsPerRow);
            if (ImGui::sliderInt("Colors Per Row", &colorsPerRowInt, 1, 64))
            {
                colorsPerRow = static_cast<usize>(colorsPerRowInt);
                ExtensionSettings::set("colorsPerRow", colorsPerRowInt);
            }
        }

        ImGui::spacing();
        ImGui::text("Display");
        ImGui::separator();

        if (ImGui::checkbox("Show Borders", &showBorders))
        {
            ExtensionSettings::set("showBorders", showBorders);
        }

        if (showBorders)
        {
            ImVec4 borderColorVec = UI::toImVec4(borderColor);
            if (ImGui::colorEdit4("Border Color", (float*)&borderColorVec, ImGui::ColorEditFlags::NoInputs | ImGui::ColorEditFlags::AlphaBar))
            {
                borderColor = UI::fromImVec4(borderColorVec);
                ExtensionSettings::set("borderColor", borderColor);
            }
            
            ImVec4 selectionColorVec = UI::toImVec4(selectionBorderColor);
            if (ImGui::colorEdit4("Selection Border Color", (float*)&selectionColorVec, ImGui::ColorEditFlags::NoInputs | ImGui::ColorEditFlags::AlphaBar))
            {
                selectionBorderColor = UI::fromImVec4(selectionColorVec);
                ExtensionSettings::set("selectionBorderColor", selectionBorderColor);
            }
        }
    }
}
