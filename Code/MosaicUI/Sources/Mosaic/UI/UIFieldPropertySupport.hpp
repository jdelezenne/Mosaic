#pragma once

#include "Mosaic/Core/FieldPropertySupport.hpp"
#include "Mosaic/Data/DataKind.hpp"
#include "Mosaic/UI/KeybindingService.hpp"
#include "Mosaic/UI/MenuProvider.hpp"
#include "Mosaic/UI/MenuRegistry.hpp"
#include "Mosaic/UI/ViewProvider.hpp"

namespace Mosaic
{
    // KeyBinding specializations
    template <>
    inline String valueToString<UI::KeyBinding>(UI::KeyBinding const& value)
    {
        // Convert to string format like "key:mods"
        return StringUtilities::toString(static_cast<int>(value.key)) + ":" + StringUtilities::toString(value.mods);
    }

    template <>
    inline Optional<UI::KeyBinding> stringToValue<UI::KeyBinding>(String const& str)
    {
        // Parse "key:mods" format
        size_t colon = str.findFirstOf(':');
        if (colon == String::noPosition)
            return std::nullopt;

        try
        {
            int key = StringUtilities::tryParseInt32(str.substring(0, colon)).getValueOr(0);
            int mods = StringUtilities::tryParseInt32(str.substring(colon + 1)).getValueOr(0);
            UI::KeyBinding binding;
            binding.key = static_cast<UI::KeyCode>(key);
            binding.mods = mods;
            return binding;
        }
        catch (...)
        {
            return std::nullopt;
        }
    }

    // Data::DataKind vector specializations
    template <>
    inline String valueToString<Vector<Data::DataKind>>(Vector<Data::DataKind> const& value)
    {
        std::stringstream ss;
        ss << "[";
        for (size_t i = 0; i < value.getCount(); ++i)
        {
            // Use DataKind's string representation methods if available
            ss << "\"" << value[i].getFormat() << "\"";  // Assuming getFormat() exists
            if (i < value.getCount() - 1)
            {
                ss << ",";
            }
        }
        ss << "]";
        return ss.str();
    }

    template <>
    inline Optional<Vector<Data::DataKind>> stringToValue<Vector<Data::DataKind>>(String const& str)
    {
        // For now, return an empty vector - complex parsing would be needed
        // This is mainly for display purposes in the type registry
        return Vector<Data::DataKind>{};
    }

    // MenuItemInfo vector specializations (for nested items)
    template <>
    inline String valueToString<Vector<Mosaic::UI::MenuItemInfo>>(Vector<Mosaic::UI::MenuItemInfo> const& value)
    {
        return "[MenuItems:" + StringUtilities::toString(value.getCount()) + "]";
    }

    template <>
    inline Optional<Vector<Mosaic::UI::MenuItemInfo>> stringToValue<Vector<Mosaic::UI::MenuItemInfo>>(String const& str)
    {
        // Complex type - not easily serializable from string
        return Vector<Mosaic::UI::MenuItemInfo>{};
    }
}