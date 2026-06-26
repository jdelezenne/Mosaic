#pragma once

#include "Mosaic/Core/Types.hpp"

namespace Mosaic
{
    /// @brief Typed capabilities
    enum class ViewCapability : uint32
    {
        None = 0,
        MultiInstance = 1 << 2, // Can create multiple instances of views
        Dockable = 1 << 3, // Views can be docked
        Floating = 1 << 4, // Views can float independently
        Closeable = 1 << 5, // Views can be closed by user
        Openable = 1 << 6, // User can manually create view instances
    };

    /// @brief Bitwise OR operator for ViewCapability
    constexpr ViewCapability operator|(ViewCapability lhs, ViewCapability rhs)
    {
        return static_cast<ViewCapability>(static_cast<uint32>(lhs) | static_cast<uint32>(rhs));
    }

    /// @brief Bitwise AND operator for ViewCapability
    constexpr ViewCapability operator&(ViewCapability lhs, ViewCapability rhs)
    {
        return static_cast<ViewCapability>(static_cast<uint32>(lhs) & static_cast<uint32>(rhs));
    }

    /// @brief Check if capability is set
    constexpr bool hasCapability(ViewCapability capabilities, ViewCapability capability)
    {
        return (capabilities & capability) == capability;
    }
}
