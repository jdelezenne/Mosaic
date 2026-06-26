#include "Mosaic/UI/View.hpp"
#include "Mosaic/UI/Utilities.hpp"
#include "Mosaic/UI/ViewService.hpp"

#include <algorithm>

namespace Mosaic::UI
{
    View::View(ViewCategory category, ViewLayoutFlags flags)
        : category(category)
        , layoutFlags(flags)
    {
    }

    void View::setupToolView(String const& id, ToolViewInfo const& info)
    {
        viewId = id;
        viewTypeId = info.id;
        title = info.title;
        icon = info.icon;
        category = ViewCategory::Tool;
        closeAction = info.closeAction;
    }

    void View::setupDocumentView(String const& id, DocumentViewInfo const& info)
    {
        viewId = id;
        viewTypeId = info.id;
        title = info.title;
        icon = info.icon;
        category = ViewCategory::Document;
    }

    void View::resetTitle()
    {
        auto const& viewRegistry = MOSAIC_SERVICE(ViewService)->getRegistry();

        if (category == ViewCategory::Tool)
        {
            auto const* info = viewRegistry.getToolView(viewTypeId);
            if (info)
            {
                title = info->title;
            }
        }
        else if (category == ViewCategory::Document)
        {
            auto const* info = viewRegistry.getDocumentView(viewTypeId);
            if (info)
            {
                title = info->title;
            }
        }
    }

    void View::render()
    {
        if (hasToolBar())
        {
            if (auto toolBar = UI::Layout::WithToolBar("ToolBar" + getId()))
            {
                renderToolBar();
            }
        }

        ImVec2 const contentSize = ImGui::getContentSize();
        float const statusBarHeight = UI::Layout::getStatusBarHeight() + UI::Layout::getItemSpacing().y * 2.0f;
        float const contentHeight = hasStatusBar() ? std::max(0.0f, contentSize.y - statusBarHeight) : contentSize.y;

        ImGui::WindowFlags const windowFlags = canContentScroll() ? ImGui::WindowFlags::AlwaysVerticalScrollbar : ImGui::WindowFlags::NoScrollbar;
        if (auto content = ImGui::WithChild("Content" + getId(), ImVec2(0.0f, contentHeight), ImGui::ChildFlags::None, windowFlags))
        {
            renderContent();
        }

        if (hasStatusBar())
        {
            if (auto statusBar = UI::Layout::WithStatusBar("StatusBar" + getId()))
            {
                renderStatusBar();
            }
        }
    }
}
