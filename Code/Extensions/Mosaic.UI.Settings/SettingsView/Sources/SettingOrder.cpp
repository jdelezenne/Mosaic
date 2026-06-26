#include "SettingOrder.hpp"

namespace Mosaic
{
    HashMap<String, HashMap<String, size_t>> SettingOrder::s_headerOrders;
    HashMap<String, HashMap<String, HashMap<String, size_t>>> SettingOrder::s_sectionOrders;

    void SettingOrder::setHeaderOrder(String const& categoryId, Vector<String> const& headerOrder)
    {
        auto& categoryOrders = s_headerOrders[categoryId];
        categoryOrders.removeAll();

        // Assign order positions: first header gets 0, second gets 1, etc.
        for (size_t i = 0; i < headerOrder.getCount(); ++i)
        {
            categoryOrders[headerOrder[i]] = i;
        }
    }

    Optional<size_t> SettingOrder::getHeaderOrder(String const& categoryId, String const& headerName)
    {
        auto categoryIt = s_headerOrders.find(categoryId);
        if (categoryIt == s_headerOrders.end())
        {
            return std::nullopt;  // No ordering defined for this category
        }

        auto headerIt = categoryIt->second.find(headerName);
        if (headerIt == categoryIt->second.end())
        {
            return std::nullopt;  // No ordering defined for this header
        }

        return headerIt->second;
    }

    void SettingOrder::setSectionOrder(String const& categoryId, String const& headerName, Vector<String> const& sectionOrder)
    {
        auto& sectionOrders = s_sectionOrders[categoryId][headerName];
        sectionOrders.removeAll();

        // Assign order positions: first section gets 0, second gets 1, etc.
        for (size_t i = 0; i < sectionOrder.getCount(); ++i)
        {
            sectionOrders[sectionOrder[i]] = i;
        }
    }

    Optional<size_t> SettingOrder::getSectionOrder(String const& categoryId, String const& headerName, String const& sectionName)
    {
        auto categoryIt = s_sectionOrders.find(categoryId);
        if (categoryIt == s_sectionOrders.end())
        {
            return std::nullopt;  // No ordering defined for this category
        }

        auto headerIt = categoryIt->second.find(headerName);
        if (headerIt == categoryIt->second.end())
        {
            return std::nullopt;  // No ordering defined for this header
        }

        auto sectionIt = headerIt->second.find(sectionName);
        if (sectionIt == headerIt->second.end())
        {
            return std::nullopt;  // No ordering defined for this section
        }

        return sectionIt->second;
    }
}
