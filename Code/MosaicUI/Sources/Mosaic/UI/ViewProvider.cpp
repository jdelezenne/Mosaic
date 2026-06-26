#include "Mosaic/UI/ViewProvider.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/ViewService.hpp"

namespace Mosaic::UI
{
    MOSAIC_ENUM_TYPE(CloseAction)
    MOSAIC_ENUM_VALUE(CloseAction, Hide)
    MOSAIC_ENUM_VALUE(CloseAction, Close)

    ViewProvider::ViewProvider(Vector<ToolViewInfo> toolViews,
                               Vector<DocumentViewInfo> documentViews)
        : toolViews(std::move(toolViews))
        , documentViews(std::move(documentViews))
    {
    }

    ViewProvider::ViewProvider(Vector<ToolViewInfo> toolViews)
        : toolViews(std::move(toolViews))
    {
    }

    ViewProvider::ViewProvider(ToolViewInfo toolView)
        : toolViews({std::move(toolView)})
    {
    }

    ViewProvider::ViewProvider(Vector<DocumentViewInfo> documentViews)
        : documentViews(std::move(documentViews))
    {
    }

    ViewProvider::ViewProvider(DocumentViewInfo documentViews)
        : documentViews({std::move(documentViews)})
    {
    }

    void ViewProvider::registerContributions()
    {
        auto* viewService = MOSAIC_SERVICE(ViewService);
        if (viewService == nullptr)
        {
            MOSAIC_LOG_ERROR("ViewProvider", "ViewService not available for registration");
            return;
        }

        ViewRegistry& registry = viewService->getRegistry();

        // Register tool views
        for (auto const& toolView : toolViews)
        {
            registry.registerToolView(toolView);
        }

        // Register document views
        for (auto const& documentView : documentViews)
        {
            registry.registerDocumentView(documentView);
        }

        // Register preview providers
        for (auto const& preview : previewProviders)
        {
            registry.registerPreviewProvider(preview);
        }

        MOSAIC_LOG_DEBUG("ViewProvider", "Registered {} tool views and {} document views", static_cast<size_t>(toolViews.getCount()), static_cast<size_t>(documentViews.getCount()));
    }

    void ViewProvider::unregisterContributions()
    {
        auto* viewService = MOSAIC_SERVICE(ViewService);
        if (viewService == nullptr)
        {
            return;
        }

        ViewRegistry& registry = viewService->getRegistry();

        // Finalize all open views provided by this provider before unregistering
        // Do this first while all services are still available
        try
        {
            for (auto const& toolView : toolViews)
            {
                viewService->finalizeViewsByType(toolView.id);
            }

            for (auto const& documentView : documentViews)
            {
                viewService->finalizeViewsByType(documentView.id);
            }
        }
        catch (std::exception const& e)
        {
            MOSAIC_LOG_ERROR("ViewProvider", "Error closing views during unregistration: {}", e.what());
        }

        // Unregister tool views from registry
        try
        {
            for (auto const& toolView : toolViews)
            {
                registry.unregisterToolView(toolView.id);
            }

            // Unregister document views from registry
            for (auto const& documentView : documentViews)
            {
                registry.unregisterDocumentView(documentView.id);
            }

            for (auto const& preview : previewProviders)
            {
                registry.unregisterPreviewProvider(preview.id);
            }
        }
        catch (std::exception const& e)
        {
            MOSAIC_LOG_ERROR("ViewProvider", "Error unregistering views from registry: {}", e.what());
        }

        MOSAIC_LOG_DEBUG("ViewProvider", "Closed all views and unregistered view provider");
    }
}

MOSAIC_REGISTER_ENUM_TYPE(Mosaic::UI::CloseAction)
