#pragma once

#include "Mosaic/Data/DataKind.hpp"
#include "Mosaic/Providers/ViewCapability.hpp"
#include "Mosaic/UI/ViewType.hpp"

namespace Mosaic
{
    /// @brief Example ViewProvider for font files demonstrating document view creation
    /// Shows how ViewProviders associate DataKinds with UI views
    class FontViewProvider final : public ViewProvider
    {
    public:
        FontViewProvider() = default;
        ~FontViewProvider() override = default;

        // ViewProvider interface
        Vector<ViewTypeInfo> getViews() const override;
        ViewCapability getCapabilities() const override;
    };
}
