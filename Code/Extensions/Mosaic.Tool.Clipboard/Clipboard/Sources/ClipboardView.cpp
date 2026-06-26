#include "ClipboardView.hpp"
#include "ClipboardService.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/UI/ImGuiFunctions.hpp"
#include "Mosaic/UI/ImageUtilities.hpp"
#include "Mosaic/UI/ToolBarLayout.hpp"
#include <filesystem>
#include <fstream>

namespace Mosaic
{
    // Helpers to avoid duplicating kind label/icon logic
    static char const* getKindEmoji(ClipboardItemKind kind)
    {
        switch (kind)
        {
            case ClipboardItemKind::Text:
                return "📝";
            case ClipboardItemKind::Link:
                return "🔗";
            case ClipboardItemKind::Email:
                return "✉️";
            case ClipboardItemKind::Color:
                return "🎨";
            case ClipboardItemKind::Image:
                return "🖼️";
            case ClipboardItemKind::Files:
                return "📂";
        }
        return "";
    }

    static char const* getKindName(ClipboardItemKind kind)
    {
        switch (kind)
        {
            case ClipboardItemKind::Text:
                return "Text";
            case ClipboardItemKind::Link:
                return "Link";
            case ClipboardItemKind::Email:
                return "Email";
            case ClipboardItemKind::Color:
                return "Color";
            case ClipboardItemKind::Image:
                return "Image";
            case ClipboardItemKind::Files:
                return "Files";
        }
        return "Unknown";
    }

    static char const* getKindCopyIcon(ClipboardItemKind kind)
    {
        switch (kind)
        {
            case ClipboardItemKind::Image:
                return "$(device-camera)";
            case ClipboardItemKind::Color:
                return "$(symbol-color)";
            default:
                return "$(copy)"; // Text/Link/Email/Files
        }
    }

    ClipboardView::ClipboardView()
        : ToolView(UI::ViewLayoutFlags::ToolBar | UI::ViewLayoutFlags::ContentScroll)
        , service(std::make_unique<ClipboardService>())
    {
    }

    ClipboardView::~ClipboardView()
    {
        if (service)
        {
            service->finalize();
        }
    }

    bool ClipboardView::initialize()
    {
        if (!service->initialize())
        {
            return false;
        }

        monitoring = ExtensionSettings::get<bool>("enabled");
        newestFirst = ExtensionSettings::get<bool>("ui/newestFirst");
        service->setMonitoringEnabled(monitoring);
        service->setMaxItems(static_cast<usize>(ExtensionSettings::get<int>("maxItems")));
        service->setChangedCallback(
            [this](Vector<ClipboardItem> const& newItems)
            {
                items = newItems;
            });
        return true;
    }

    void ClipboardView::renderToolBar()
    {
        Mosaic::UI::Toolbar::rowWithRightButtons(
            [this]()
            {
                if (ImGui::checkbox("$(record)", &monitoring))
                {
                    service->setMonitoringEnabled(monitoring);
                }
                if (ImGui::isItemHovered())
                {
                    ImGui::setItemTooltip("Monitoring clipboard changes");
                }

                ImGui::sameLine();

                int orderIdx = newestFirst ? 0 : 1;
                ImGui::setNextItemWidth(80.0f);
                if (ImGui::combo("Order", &orderIdx, std::initializer_list<StringView>{"Newest", "Oldest"}))
                {
                    newestFirst = (orderIdx == 0);
                    ExtensionSettings::set("ui/newestFirst", newestFirst);
                }

                ImGui::sameLine();

                ImGui::setNextItemWidth(90.0f);
                auto kindLabel = [](int idx) -> String
                {
                    if (idx == 0)
                    {
                        return String("All");
                    }
                    ClipboardItemKind k = ClipboardItemKind::Text;

                    if (idx == 1)
                    {
                        k = ClipboardItemKind::Text;
                    }
                    else if (idx == 2)
                    {
                        k = ClipboardItemKind::Link;
                    }
                    else if (idx == 3)
                    {
                        k = ClipboardItemKind::Email;
                    }
                    else if (idx == 4)
                    {
                        k = ClipboardItemKind::Color;
                    }
                    else if (idx == 5)
                    {
                        k = ClipboardItemKind::Image;
                    }
                    else if (idx == 6)
                    {
                        k = ClipboardItemKind::Files;
                    }
                    String out = getKindEmoji(k);
                    out += " ";
                    out += getKindName(k);
                    return out;
                };
                int kindIdx = kindFilter;
                String kindPreview = kindLabel(kindIdx);
                if (ImGui::beginCombo("Kind", kindPreview))
                {
                    for (int i = 0; i <= 6; ++i)
                    {
                        bool selected = (i == kindIdx);
                        if (ImGui::selectable(kindLabel(i), selected))
                        {
                            kindIdx = i;
                        }
                    }
                    ImGui::endCombo();
                }
                kindFilter = kindIdx;

                ImGui::sameLine();

                // App filter with icons in the dropdown
                appOptions.removeAll();
                appOptionIds.removeAll();
                appOptions.emplaceLast("All");
                appOptionIds.emplaceLast("");
                {
                    HashSet<String> seen;
                    auto snapshotForApps = service->getHistorySnapshot();

                    for (auto const& it : snapshotForApps)
                    {
                        if (!it.sourceAppName.isEmpty() && !seen.contains(it.sourceAppName))
                        {
                            seen.insert(it.sourceAppName);
                            appOptions.append(it.sourceAppName);
                            appOptionIds.append(it.sourceAppId);
                        }
                    }
                }
                ImGui::setNextItemWidth(100.0f);
                int appIdx = 0;
                if (!appFilter.isEmpty())
                {
                    for (size_t i = 1; i < appOptions.getCount(); ++i)
                    {
                        if (appOptions[i] == appFilter)
                        {
                            appIdx = static_cast<int>(i);
                            break;
                        }
                    }
                }
                String preview = appOptions[static_cast<size_t>(appIdx)];
                if (ImGui::beginCombo("App", preview))
                {
                    for (size_t i = 0; i < appOptions.getCount(); ++i)
                    {
                        bool selected = (static_cast<int>(i) == appIdx);
                        if (i > 0)
                        {
                            String const& appId = appOptionIds[i];
                            for (auto const& it : service->getHistorySnapshot())
                            {
                                if (it.sourceAppId == appId && !it.sourceAppIconPng.isEmpty())
                                {
                                    auto& cached = appIconCache[it.sourceAppId];
                                    if (!cached.isLoaded())
                                    {
                                        auto imageBuffer = Mosaic::ImageUtilities::loadImageFromMemory(it.sourceAppIconPng.asPointer(), it.sourceAppIconPng.getCount());
                                        Mosaic::ImageUtilities::assignTextureFromImageData(cached, imageBuffer);
                                    }
                                    uint32 tex = cached.getId();
                                    if (tex != 0)
                                    {
                                        float sz = ImGui::getTextLineHeight();
                                        ImGui::image((ImTextureID)(uintptr_t)tex, ImVec2(sz, sz));
                                        ImGui::sameLine();
                                    }
                                    break;
                                }
                            }
                        }

                        if (ImGui::selectable(appOptions[i], selected))
                        {
                            appIdx = static_cast<int>(i);
                        }
                    }
                    ImGui::endCombo();
                }
                if (appIdx <= 0)
                {
                    appFilter.removeAll();
                }
                else
                {
                    appFilter = appOptions[static_cast<size_t>(appIdx)];
                }
            },
            [](float)
            {
            },
            {"$(trash) Clear", "$(layout-sidebar-right)"},
            [this]()
            {
                if (ImGui::button("$(trash) Clear"))
                {
                    service->clearHistory();
                }
                ImGui::sameLine();
                if (ImGui::button("$(layout-sidebar-right)"))
                {
                    detailsVisible = !detailsVisible;
                }
            });
    }

    void ClipboardView::renderContent()
    {
        Vector<ClipboardItem> snapshot = service->getHistorySnapshot();

        ImVec2 const avail = ImGui::getContentSize();
        float const splitterThickness = 6.0f;
        float const minLeft = 200.0f;
        float const minRight = 260.0f;

        float leftW = avail.x;
        if (detailsVisible)
        {
            detailsWidth = std::min(std::max(detailsWidth, minRight), std::max(minRight, avail.x - splitterThickness - minLeft));
            leftW = std::max(minLeft, avail.x - splitterThickness - detailsWidth);
        }

        ImGui::beginChild("ClipboardList", ImVec2(leftW, avail.y), ImGui::ChildFlags::None);

        float const lineH = ImGui::getFrameHeight();
        float const rowH = std::floor(lineH * 1.6f + 0.5f);

        if (ImGui::beginTable("ClipboardTable", 3, ImGui::TableFlags::RowBg | ImGui::TableFlags::SizingFixedFit | ImGui::TableFlags::ScrollY, ImVec2(0, 0)))
        {
            ImGui::tableSetupColumn("App", ImGui::TableColumnFlags::WidthFixed, lineH * 1.8f);
            ImGui::tableSetupColumn("Kind", ImGui::TableColumnFlags::WidthFixed, lineH * 1.4f);
            ImGui::tableSetupColumn("Preview", ImGui::TableColumnFlags::WidthStretch);

            Vector<int> filtered;
            filtered.reserve(snapshot.getCount());

            for (int i = 0; i < static_cast<int>(snapshot.getCount()); ++i)
            {
                int idx = newestFirst ? i : (static_cast<int>(snapshot.getCount()) - 1 - i);
                ClipboardItem const& it = snapshot[static_cast<size_t>(idx)];

                if (kindFilter != 0)
                {
                    ClipboardItemKind required = ClipboardItemKind::Text;
                    switch (kindFilter)
                    {
                        case 1:
                            required = ClipboardItemKind::Text;
                            break;
                        case 2:
                            required = ClipboardItemKind::Link;
                            break;
                        case 3:
                            required = ClipboardItemKind::Email;
                            break;
                        case 4:
                            required = ClipboardItemKind::Color;
                            break;
                        case 5:
                            required = ClipboardItemKind::Image;
                            break;
                        case 6:
                            required = ClipboardItemKind::Files;
                            break;
                        default:
                            break;
                    }

                    if (it.kind != required)
                    {
                        continue;
                    }
                }
                if (!appFilter.isEmpty() && it.sourceAppName != appFilter)
                {
                    continue;
                }
                filtered.append(idx);
            }

            for (int row = 0; row < static_cast<int>(filtered.getCount()); ++row)
            {
                int const modelIdx = filtered[static_cast<size_t>(row)];
                ClipboardItem const& item = snapshot[static_cast<size_t>(modelIdx)];

                ImGui::tableNextRow(ImGui::TableRowFlags::None, rowH);
                ImGui::pushID(String("clip_") + StringUtilities::toString(item.timestampMs));

                bool isSelected = (selectedIndex == row);
                ImGui::tableSetColumnIndex(0);
                float const rowStartY = ImGui::getCursorPosY();

                // Column 0: App icon with tooltip
                ImGui::tableSetColumnIndex(0);
                {
                    float iconSize = lineH * 1.2f;
                    ImGui::setCursorPosY(rowStartY + (rowH - iconSize) * 0.5f);

                    if (!item.sourceAppIconPng.isEmpty())
                    {
                        auto& cachedIcon = appIconCache[item.sourceAppId];
                        if (!cachedIcon.isLoaded())
                        {
                            auto imageBuffer = Mosaic::ImageUtilities::loadImageFromMemory(item.sourceAppIconPng.asPointer(), item.sourceAppIconPng.getCount());
                            Mosaic::ImageUtilities::assignTextureFromImageData(cachedIcon, imageBuffer);
                        }
                        uint32 tex = cachedIcon.getId();
                        if (tex != 0)
                        {
                            ImGui::image((ImTextureID)(uintptr_t)tex, ImVec2(iconSize, iconSize));

                            if (!item.sourceAppName.isEmpty() && ImGui::isItemHovered())
                            {
                                ImGui::setItemTooltip(item.sourceAppName);
                            }
                        }
                    }
                    else
                    {
                        // Ensure we submit an item even when no icon is available to satisfy layout bounds
                        ImGui::dummy(ImVec2(iconSize, iconSize));
                    }
                }

                // Column 1: Kind emoji
                ImGui::tableSetColumnIndex(1);
                {
                    ImGui::setCursorPosY(rowStartY + (rowH - lineH) * 0.5f);
                    char const* emoji = "";
                    switch (item.kind)
                    {
                        case ClipboardItemKind::Text:
                            emoji = "📝";
                            break;
                        case ClipboardItemKind::Link:
                            emoji = "🔗";
                            break;
                        case ClipboardItemKind::Email:
                            emoji = "✉️";
                            break;
                        case ClipboardItemKind::Color:
                            emoji = "🎨";
                            break;
                        case ClipboardItemKind::Image:
                            emoji = "🖼️";
                            break;
                        case ClipboardItemKind::Files:
                            emoji = "📂";
                            break;
                    }

                    if (*emoji != '\0')
                    {
                        ImGui::textDisabled(emoji);
                    }
                    else
                    {
                        ImGui::dummy(ImVec2(lineH, lineH));
                    }
                }

                // Column 2: One-line preview
                ImGui::tableSetColumnIndex(2);
                {
                    ImGui::setCursorPosY(rowStartY + (rowH - lineH) * 0.5f);

                    if (item.kind == ClipboardItemKind::Text || item.kind == ClipboardItemKind::Link || item.kind == ClipboardItemKind::Email)
                    {
                        ImGui::textDisabled(item.text);
                    }
                    else if (item.kind == ClipboardItemKind::Files)
                    {
                        if (!item.filePaths.isEmpty())
                        {
                            int extra = static_cast<int>(item.filePaths.getCount()) - 1;

                            if (extra > 0)
                            {
                                String line = item.filePaths.front() + "  (+" + StringUtilities::toString(extra) + ")";
                                ImGui::textDisabled(line);
                            }
                            else
                            {
                                ImGui::textDisabled(item.filePaths.front());
                            }
                        }
                    }
                    else if (item.kind == ClipboardItemKind::Image)
                    {
                        if (!item.imagePng.isEmpty())
                        {
                            uint64_t key = hashBytes(item.imagePng);
                            auto& cachedImage = imageCache[key];

                            if (!cachedImage.isLoaded())
                            {
                                auto imageBuffer = Mosaic::ImageUtilities::loadImageFromMemory(item.imagePng.asPointer(), item.imagePng.getCount());
                                Mosaic::ImageUtilities::assignTextureFromImageData(cachedImage, imageBuffer);
                            }
                            uint32 tex = cachedImage.getId();

                            if (tex != 0)
                            {
                                float maxH = rowH - 6.0f;
                                float ratio = (cachedImage.getHeight() > 0) ? (static_cast<float>(cachedImage.getWidth()) / static_cast<float>(cachedImage.getHeight())) : 1.0f;
                                float drawW = maxH * ratio;
                                ImGui::setCursorPosY(rowStartY + (rowH - maxH) * 0.5f);
                                ImGui::image((ImTextureID)(uintptr_t)tex, ImVec2(drawW, maxH));
                            }
                            else
                            {
                                ImGui::dummy(ImVec2(lineH, lineH));
                            }
                        }
                        else
                        {
                            ImGui::dummy(ImVec2(lineH, lineH));
                        }
                    }
                    else if (item.kind == ClipboardItemKind::Color)
                    {
                        uint8 r = (item.colorRGBA >> 24) & 0xFF;
                        uint8 g = (item.colorRGBA >> 16) & 0xFF;
                        uint8 b = (item.colorRGBA >> 8) & 0xFF;
                        uint8 a = (item.colorRGBA) & 0xFF;
                        float radius = (rowH - 8.0f) * 0.5f;
                        ImVec2 p = ImGui::getCursorScreenPos();
                        ImVec2 center = ImVec2(p.x + radius, p.y + radius);
                        ImGui::getWindowDrawContext().addCircleFilled(center, radius, IM_COL32(r, g, b, a));
                        ImGui::dummy(ImVec2(radius * 2.0f + 8.0f, radius * 2.0f));
                        char buf[16];
                        snprintf(buf, sizeof(buf), "#%02X%02X%02X%02X", r, g, b, a);
                        ImGui::sameLine();
                        ImGui::textDisabled(buf);
                    }
                }

                // Full-row selectable overlay (after content to avoid pushing items down)
                ImGui::tableSetColumnIndex(0);
                ImGui::setCursorPosY(rowStartY);
                if (ImGui::selectable("##row", isSelected, ImGui::SelectableFlags::SpanAllColumns | ImGui::SelectableFlags::AllowDoubleClick, ImVec2(0, rowH)))
                {
                    selectedIndex = row;

                    if (ImGui::isMouseDoubleClicked(ImGui::MouseButton::Left))
                    {
                        if (item.kind == ClipboardItemKind::Text)
                        {
                            service->copyText(item.text);
                        }
                        else if (item.kind == ClipboardItemKind::Files)
                        {
                            service->copyFiles(item.filePaths);
                        }
                    }
                }

                if (ImGui::beginPopupContextItem(String("RowMenu##") + StringUtilities::toString(item.timestampMs)))
                {
                    if (item.kind == ClipboardItemKind::Text || item.kind == ClipboardItemKind::Link || item.kind == ClipboardItemKind::Email)
                    {
                        String label = String(getKindCopyIcon(item.kind)) + " Copy " + getKindName(item.kind);
                        if (ImGui::menuItem(label))
                        {
                            service->copyText(item.text);
                        }
                    }
                    else if (item.kind == ClipboardItemKind::Files)
                    {
                        String label = String(getKindCopyIcon(item.kind)) + " Copy Files";
                        if (ImGui::menuItem(label))
                        {
                            service->copyFiles(item.filePaths);
                        }
                    }
                    else if (item.kind == ClipboardItemKind::Image)
                    {
                        String label = String(getKindCopyIcon(item.kind)) + " Copy Image";
                        if (ImGui::menuItem(label))
                        {
                            if (!item.imagePng.isEmpty())
                            {
                                MOSAIC_WITH_SERVICE(SystemService, { service->copyImageToClipboard(item.imagePng); });
                            }
                        }
                    }
                    else if (item.kind == ClipboardItemKind::Color)
                    {
                        String label = String(getKindCopyIcon(item.kind)) + " Copy Hex";
                        if (ImGui::menuItem(label))
                        {
                            uint8 r = (item.colorRGBA >> 24) & 0xFF;
                            uint8 g = (item.colorRGBA >> 16) & 0xFF;
                            uint8 b = (item.colorRGBA >> 8) & 0xFF;
                            uint8 a = (item.colorRGBA) & 0xFF;
                            char buf[16];
                            snprintf(buf, sizeof(buf), "#%02X%02X%02X%02X", r, g, b, a);
                            MOSAIC_WITH_SERVICE(SystemService, { service->copyToClipboard(String(buf)); });
                        }
                    }

                    ImGui::separator();

                    if (ImGui::menuItem("$(trash) Remove"))
                    {
                        service->removeItemAt(static_cast<usize>(modelIdx));
                    }
                    ImGui::endPopup();
                }

                ImGui::popID();
            }
            ImGui::endTable();
        }

        ImGui::endChild();

        if (detailsVisible)
        {
            ImGui::sameLine(0.0f, 0.0f);
            ImGui::invisibleButton("##clipboard_split", ImVec2(splitterThickness, avail.y));
            {
                ImVec2 const splitMin = ImGui::getItemRectMin();
                ImVec2 const splitMax = ImGui::getItemRectMax();
                ImU32 splitCol = ImGui::getColorU32(ImGui::Color::Separator);
                ImGui::getWindowDrawContext().addRectFilled(splitMin, splitMax, splitCol);
            }

            if (ImGui::isItemActive())
            {
                float dx = ImGui::getIO().MouseDelta.x;
                detailsWidth = std::min(std::max(detailsWidth - dx, minRight), std::max(minRight, avail.x - splitterThickness - minLeft));
            }

            if (ImGui::isItemHovered())
            {
                ImGui::setMouseCursor(ImGui::MouseCursor::ResizeEW);
            }

            ImGui::sameLine(0.0f, 0.0f);
            ImGui::beginChild("ClipboardDetails", ImVec2(std::max(0.0f, avail.x - leftW - splitterThickness), avail.y), ImGui::ChildFlags::None);

            int modelIdx = -1;
            if (selectedIndex >= 0)
            {
                Vector<int> filtered;
                filtered.reserve(snapshot.getCount());
                for (int i = 0; i < static_cast<int>(snapshot.getCount()); ++i)
                {
                    int idx = newestFirst ? i : (static_cast<int>(snapshot.getCount()) - 1 - i);
                    ClipboardItem const& it = snapshot[static_cast<size_t>(idx)];

                    if (kindFilter != 0)
                    {
                        ClipboardItemKind required = ClipboardItemKind::Text;
                        switch (kindFilter)
                        {
                            case 1:
                                required = ClipboardItemKind::Text;
                                break;
                            case 2:
                                required = ClipboardItemKind::Link;
                                break;
                            case 3:
                                required = ClipboardItemKind::Email;
                                break;
                            case 4:
                                required = ClipboardItemKind::Color;
                                break;
                            case 5:
                                required = ClipboardItemKind::Image;
                                break;
                            case 6:
                                required = ClipboardItemKind::Files;
                                break;
                            default:
                                break;
                        }

                        if (it.kind != required)
                        {
                            continue;
                        }
                    }

                    if (!appFilter.isEmpty() && it.sourceAppName != appFilter)
                    {
                        continue;
                    }
                    filtered.append(idx);
                }
                if (selectedIndex < static_cast<int>(filtered.getCount()))
                {
                    modelIdx = filtered[static_cast<size_t>(selectedIndex)];
                }
            }

            if (modelIdx >= 0)
            {
                ClipboardItem const& sel = snapshot[static_cast<size_t>(modelIdx)];

                ImVec2 const dAvail = ImGui::getContentSize();
                float const previewH = std::max(140.0f, std::min(dAvail.y * 0.65f, dAvail.y - 160.0f));

                if (ImGui::beginChild("DetailsPreview", ImVec2(0, previewH), ImGui::ChildFlags::None))
                {
                    if (sel.kind == ClipboardItemKind::Text || sel.kind == ClipboardItemKind::Link || sel.kind == ClipboardItemKind::Email)
                    {
                        ImVec2 sz(ImGui::getContentSize().x, previewH);
                        String displayText;
                        displayText.reserve(sel.text.getCount());
                        int run = 0;
                        for (size_t i = 0; i < sel.text.getCount();)
                        {
                            unsigned char c = static_cast<unsigned char>(sel.text[i]);
                            bool isSpace = (c <= 0x20);

                            if (isSpace)
                            {
                                run = 0;
                                displayText.append(sel.text[i]);
                                ++i;
                                continue;
                            }
                            size_t start = i;
                            // Advance by UTF-8 codepoint length
                            if ((c & 0x80) == 0x00)
                            {
                                i += 1;
                            }
                            else if ((c & 0xE0) == 0xC0)
                            {
                                i += 2;
                            }
                            else if ((c & 0xF0) == 0xE0)
                            {
                                i += 3;
                            }
                            else
                            {
                                i += 4;
                            }
                            displayText.append(sel.text.asPointer() + start, i - start);
                            ++run;

                            if (run >= 32)
                            {
                                displayText += "\xE2\x80\x8B"; // ZERO WIDTH SPACE for char wrapping
                                run = 0;
                            }
                        }
                        ImGui::inputTextMultiline("##clip_text", displayText, sz, ImGui::InputTextFlags::ReadOnly | ImGui::InputTextFlags::NoHorizontalScroll);
                        if (ImGui::beginPopupContextItem("TextPreviewMenu"))
                        {
                            if (ImGui::menuItem("Copy"))
                            {
                                service->copyText(sel.text);
                            }
                            ImGui::endPopup();
                        }
                    }
                    else if (sel.kind == ClipboardItemKind::Files)
                    {
                        // Selectable list with wrapping disabled per item; enable selection by row
                        if (ImGui::beginTable("FilesList", 1, ImGui::TableFlags::RowBg | ImGui::TableFlags::ScrollY, ImVec2(0, previewH)))
                        {
                            for (auto const& p : sel.filePaths)
                            {
                                ImGui::tableNextRow();
                                ImGui::tableSetColumnIndex(0);
                                ImGui::selectable(p, false);
                            }
                            ImGui::endTable();
                        }
                    }
                    else if (sel.kind == ClipboardItemKind::Image)
                    {
                        if (!sel.imagePng.isEmpty())
                        {
                            uint64_t key = hashBytes(sel.imagePng);
                            auto& cached = imageCache[key];

                            if (!cached.isLoaded())
                            {
                                auto imageBuffer = Mosaic::ImageUtilities::loadImageFromMemory(sel.imagePng.asPointer(), sel.imagePng.getCount());
                                Mosaic::ImageUtilities::assignTextureFromImageData(cached, imageBuffer);
                            }
                            uint32 tex = cached.getId();

                            if (tex != 0)
                            {
                                float availW = ImGui::getContentSize().x;
                                float ratio = (cached.getHeight() > 0) ? (static_cast<float>(cached.getWidth()) / static_cast<float>(cached.getHeight())) : 1.0f;
                                float drawW = std::min(availW, previewH * ratio);
                                float drawH = drawW / ratio;
                                ImGui::image((ImTextureID)(uintptr_t)tex, ImVec2(drawW, drawH));
                            }
                        }
                    }
                    else if (sel.kind == ClipboardItemKind::Color)
                    {
                        uint8 r = (sel.colorRGBA >> 24) & 0xFF;
                        uint8 g = (sel.colorRGBA >> 16) & 0xFF;
                        uint8 b = (sel.colorRGBA >> 8) & 0xFF;
                        uint8 a = (sel.colorRGBA) & 0xFF;
                        float radius = std::min(48.0f, previewH * 0.35f);
                        ImVec2 p = ImGui::getCursorScreenPos();
                        ImVec2 center = ImVec2(p.x + radius, p.y + radius);
                        ImGui::getWindowDrawContext().addCircleFilled(center, radius, IM_COL32(r, g, b, a));
                        ImGui::dummy(ImVec2(radius * 2.0f, radius * 2.0f));
                        char buf[16];
                        snprintf(buf, sizeof(buf), "#%02X%02X%02X%02X", r, g, b, a);
                        ImVec2 textSize = ImGui::measureText(buf);
                        float textX = p.x + radius - textSize.x * 0.5f;
                        float textY = p.y + radius * 2.0f + ImGui::getTextLineHeight() * 0.25f;
                        ImGui::setCursorScreenPos(ImVec2(textX, textY));
                        ImGui::text(buf);
                    }
                }
                ImGui::endChild();

                ImGui::separator();

                if (ImGui::beginTable("DetailsInfo", 2, ImGui::TableFlags::SizingFixedFit | ImGui::TableFlags::RowBg, ImVec2(0, 0)))
                {
                    ImGui::tableSetupColumn("Label", ImGui::TableColumnFlags::WidthFixed, 180.0f);
                    ImGui::tableSetupColumn("Value", ImGui::TableColumnFlags::WidthStretch);

                    auto labelValue = [](char const* label, String const& value)
                    {
                        ImGui::tableNextRow();
                        ImGui::tableSetColumnIndex(0);
                        ImGui::textDisabled(label);
                        ImGui::tableSetColumnIndex(1);
                        ImGui::textDisabled(value);
                    };

                    String kindText = (sel.kind == ClipboardItemKind::Text ? "Text" : sel.kind == ClipboardItemKind::Link ? "Link"
                                                                                  : sel.kind == ClipboardItemKind::Email  ? "Email"
                                                                                  : sel.kind == ClipboardItemKind::Color  ? "Color"
                                                                                  : sel.kind == ClipboardItemKind::Image  ? "Image"
                                                                                                                          : "Files");

                    // Application with icon in value cell
                    ImGui::tableNextRow();
                    ImGui::tableSetColumnIndex(0);
                    ImGui::textDisabled("Application");
                    ImGui::tableSetColumnIndex(1);
                    {
                        float iconSize = 16.0f;
                        if (!sel.sourceAppIconPng.isEmpty())
                        {
                            auto& cachedIcon = appIconCache[sel.sourceAppId];

                            if (!cachedIcon.isLoaded())
                            {
                                auto imageBuffer = Mosaic::ImageUtilities::loadImageFromMemory(sel.sourceAppIconPng.asPointer(), sel.sourceAppIconPng.getCount());
                                Mosaic::ImageUtilities::assignTextureFromImageData(cachedIcon, imageBuffer);
                            }
                            uint32 tex = cachedIcon.getId();

                            if (tex != 0)
                            {
                                ImGui::image((ImTextureID)(uintptr_t)tex, ImVec2(iconSize, iconSize));
                                ImGui::sameLine();
                            }
                        }
                        ImGui::textDisabled(sel.sourceAppName.isEmpty() ? "Unknown" : sel.sourceAppName);
                    }
                    labelValue("Type", kindText);

                    if (sel.kind == ClipboardItemKind::Image)
                    {
                        uint64_t key = hashBytes(sel.imagePng);
                        auto& cached = imageCache[key];
                        if (cached.isLoaded())
                        {
                            labelValue("Image dimensions", StringUtilities::toString(cached.getWidth()) + "x" + StringUtilities::toString(cached.getHeight()));
                        }
                        labelValue("Image size", StringUtilities::toString(static_cast<int>(sel.imagePng.getCount() / 1024)) + " KB");
                    }
                    else if (sel.kind == ClipboardItemKind::Files)
                    {
                        labelValue("Files", StringUtilities::toString(sel.filePaths.getCount()));
                    }
                    else if (sel.kind == ClipboardItemKind::Text || sel.kind == ClipboardItemKind::Email || sel.kind == ClipboardItemKind::Link)
                    {
                        labelValue("Characters", StringUtilities::toString(sel.text.getCount()));
                    }

                    ImGui::endTable();
                }
            }

            ImGui::endChild();
        }
    }
}
