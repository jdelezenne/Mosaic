#pragma once

#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/TypeInfo/TypeInfo.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Data/DataHandle.hpp"
#include "Mosaic/Data/DataSource.hpp"
#include "Mosaic/Data/DataType.hpp"
#include "Mosaic/Providers/Provider.hpp"
#include "Mosaic/UI/PreviewProvider.hpp"

#include <functional>

namespace Mosaic::UI
{
    class View;

    /// @brief Defines what happens when a view is closed via UI
    enum class CloseAction
    {
        Hide,   // View is hidden but state is preserved
        Close,  // View is actually closed and destroyed
    };

    /// @brief Information for contributing tool views to the UI system
    /// Tool views are standalone views that can be opened/closed/toggled
    struct ToolViewInfo final
    {
        MOSAIC_TYPE_INFO(ToolViewInfo)

    public:
        String id;
        String title;
        String icon;
        String description;
        CloseAction closeAction = CloseAction::Hide;
        bool allowMultipleInstances = false;
        std::function<std::unique_ptr<View>()> createView;

        MOSAIC_FIELD(id)
        MOSAIC_FIELD(title)
        MOSAIC_FIELD(icon)
        MOSAIC_FIELD(description)
        MOSAIC_FIELD(closeAction)
        MOSAIC_FIELD(allowMultipleInstances)
        MOSAIC_FIELD(createView)
    };

    /// @brief Information for contributing document views to the UI system
    /// Document views are associated with data types and show content
    struct DocumentViewInfo final
    {
        MOSAIC_TYPE_INFO(DocumentViewInfo)

    public:
        String id;
        String title;
        String icon;
        String description;
        Vector<TypeId> supportedTypes;
        std::function<std::unique_ptr<View>()> createView;

        MOSAIC_FIELD(id)
        MOSAIC_FIELD(title)
        MOSAIC_FIELD(icon)
        MOSAIC_FIELD(description)
        MOSAIC_FIELD(supportedTypes)
        MOSAIC_FIELD(createView)
    };

    /// @brief Provider that contributes view types to the UI system
    /// Created by extension modules with ToolViewInfo and DocumentViewInfo structures
    class ViewProvider final : public Provider
    {
        MOSAIC_DERIVED_TYPE_INFO(ViewProvider, Provider)

    private:
        Vector<ToolViewInfo> toolViews;
        Vector<DocumentViewInfo> documentViews;
        Vector<PreviewProviderInfo> previewProviders;

    public:
        /// @brief Create a view provider with tool and document views
        ViewProvider(Vector<ToolViewInfo> toolViews,
                     Vector<DocumentViewInfo> documentViews);

        ViewProvider(Vector<ToolViewInfo> toolViews,
                     Vector<DocumentViewInfo> documentViews,
                     Vector<PreviewProviderInfo> previewProviders)
            : toolViews(std::move(toolViews))
            , documentViews(std::move(documentViews))
            , previewProviders(std::move(previewProviders))
        {
        }

        /// @brief Create a view provider with tool views
        ViewProvider(ToolViewInfo toolViews);

        /// @brief Create a view provider with a tool view
        ViewProvider(Vector<ToolViewInfo> toolViews);

        /// @brief Create a view provider with document views
        ViewProvider(Vector<DocumentViewInfo> documentViews);

        /// @brief Create a view provider with a document view
        ViewProvider(DocumentViewInfo documentViews);

        void registerContributions() override;
        void unregisterContributions() override;
    };
}
