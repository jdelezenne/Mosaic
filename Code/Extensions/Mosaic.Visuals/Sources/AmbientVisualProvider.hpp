#pragma once

#include "AmbientVisualService.hpp"
#include "AmbientVisualTypes.hpp"

#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/TypeInfo/TypeInfo.hpp"
#include "Mosaic/Providers/Provider.hpp"

namespace Mosaic
{
    /// @brief Abstract interface for workspace effect providers
    /// This enables automatic discovery and registration of workspace effects
    class AmbientVisualProvider : public Provider
    {
        MOSAIC_DERIVED_TYPE_INFO(AmbientVisualProvider, Provider)

    protected:
        AmbientVisualProvider() = default;

    public:
        ~AmbientVisualProvider() override = default;

        /// @brief Create an instance of this workspace effect
        virtual UniquePtr<AmbientVisual> createEffect() = 0;

        /// @brief Check if this effect supports foreground mode
        virtual bool supportsForegroundMode() const
        {
            return false;
        }

        // Expose as readonly property for TypeInfo
        MOSAIC_PROPERTY_READONLY(supportsForegroundMode)
    };
}
