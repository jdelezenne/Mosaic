#include "Mosaic/UI/ToolBarRegistry.hpp"

#include "Mosaic/Core/StringUtilities.hpp"

#include <algorithm>

namespace Mosaic::UI
{
    void ToolBarRegistry::registerToolBar(ToolBar const& toolbar)
    {
        toolbars[toolbar.id] = toolbar;

        // Sort the items after registration
        auto it = toolbars.find(toolbar.id);
        if (it != toolbars.end())
        {
            sortToolBarItems(it->second.items);
        }
    }

    void ToolBarRegistry::addToolBarItem(String const& toolbarId, ToolBarItem const& item)
    {
        auto it = toolbars.find(toolbarId);
        if (it != toolbars.end())
        {
            it->second.items.append(item);
            sortToolBarItems(it->second.items);
        }
    }

    void ToolBarRegistry::addCommandButton(String const& toolbarId,
                                           String const& itemId,
                                           String const& commandId,
                                           ToolBarItemSize size,
                                           String const& group,
                                           int priority)
    {
        ToolBarItem item;
        item.type = ToolBarItemType::Command;
        item.id = itemId;
        item.commandId = commandId;
        item.size = size;
        item.group = group;
        item.priority = priority;

        addToolBarItem(toolbarId, item);
    }

    void ToolBarRegistry::addSeparator(String const& toolbarId,
                                       String const& group,
                                       int priority)
    {
        ToolBarItem item;
        item.type = ToolBarItemType::Separator;
        item.id = "separator_" + StringUtilities::toString(priority);
        item.group = group;
        item.priority = priority;

        addToolBarItem(toolbarId, item);
    }

    void ToolBarRegistry::addSpacer(String const& toolbarId,
                                    String const& group,
                                    int priority)
    {
        ToolBarItem item;
        item.type = ToolBarItemType::Spacer;
        item.id = "spacer_" + StringUtilities::toString(priority);
        item.group = group;
        item.priority = priority;

        addToolBarItem(toolbarId, item);
    }

    void ToolBarRegistry::removeToolBarItem(String const& toolbarId, String const& itemId)
    {
        auto it = toolbars.find(toolbarId);
        if (it != toolbars.end())
        {
            auto& items = it->second.items;
            items.removeRange(
                std::remove_if(items.begin(), items.end(), [&itemId](ToolBarItem const& item)
                               {
                                   return item.id == itemId;
                               }),
                items.end());
        }
    }

    ToolBar const* ToolBarRegistry::getToolBar(String const& id) const
    {
        auto it = toolbars.find(id);
        return (it != toolbars.end()) ? &it->second : nullptr;
    }

    Vector<ToolBar const*> ToolBarRegistry::getToolBarsInArea(String const& area) const
    {
        Vector<ToolBar const*> result;

        for (auto const& [id, toolbar] : toolbars)
        {
            if (toolbar.area == area)
            {
                result.append(&toolbar);
            }
        }

        // Sort by priority
        std::sort(result.begin(), result.end(), [](ToolBar const* a, ToolBar const* b)
                  {
                      return a->priority < b->priority;
                  });

        return result;
    }

    Vector<ToolBar const*> ToolBarRegistry::getToolBars() const
    {
        Vector<ToolBar const*> result;
        result.reserve(toolbars.getCount());

        for (auto const& [id, toolbar] : toolbars)
        {
            result.append(&toolbar);
        }

        // Sort by area, then by priority
        std::sort(result.begin(), result.end(), [](ToolBar const* a, ToolBar const* b)
                  {
                      if (a->area != b->area)
                      {
                          return a->area < b->area;
                      }
                      return a->priority < b->priority;
                  });

        return result;
    }

    bool ToolBarRegistry::hasToolBar(String const& id) const
    {
        return toolbars.find(id) != toolbars.end();
    }

    void ToolBarRegistry::setToolBarVisible(String const& id, bool visible)
    {
        auto it = toolbars.find(id);
        if (it != toolbars.end())
        {
            it->second.visible = visible;
        }
    }

    void ToolBarRegistry::clear()
    {
        toolbars.removeAll();
    }

    void ToolBarRegistry::sortToolBarItems(Vector<ToolBarItem>& items)
    {
        // Sort by group first, then by priority within group
        std::stable_sort(items.begin(), items.end(), [](ToolBarItem const& a, ToolBarItem const& b)
                         {
                             if (a.group != b.group)
                             {
                                 return a.group < b.group;
                             }
                             return a.priority < b.priority;
                         });
    }
}
