#pragma once

#include "Mosaic/Core/CallbackManager.hpp"
#include "Mosaic/UI/PreviewProvider.hpp"
#include "Mosaic/UI/View.hpp"
#include "Mosaic/UI/ViewProvider.hpp"

#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/Foundation.hpp"

#include <functional>

namespace Mosaic::UI
{
    class ViewRegistry
    {
    private:
        HashMap<String, ToolViewInfo> toolViews;
        HashMap<String, DocumentViewInfo> documentViews;
        Vector<PreviewProviderInfo> previewProviders;

        // Callbacks for view registration changes using CallbackManager
        using ToolViewRegisteredCallbackType = std::function<void(ToolViewInfo const&)>;
        using ToolViewUnregisteredCallbackType = std::function<void(String const&)>;

        Delegate<void(ToolViewInfo const&)> toolViewRegisteredCallbacks;
        Delegate<void(String const&)> toolViewUnregisteredCallbacks;

    public:
        ViewRegistry() = default;
        ~ViewRegistry() = default;

        // View registration (called by ViewProvider during registerContributions)
        void registerToolView(ToolViewInfo const& info);
        void registerDocumentView(DocumentViewInfo const& info);
        void unregisterToolView(String const& viewId);
        void unregisterDocumentView(String const& viewId);

        // Preview providers
        void registerPreviewProvider(PreviewProviderInfo const& info);
        void unregisterPreviewProvider(String const& id);

        // Query
        Vector<PreviewProviderInfo> getPreviewProvidersForType(TypeId typeId) const;

        // View queries
        Vector<ToolViewInfo> getAllToolViews() const;
        Vector<DocumentViewInfo> getAllDocumentViews() const;

        ToolViewInfo const* getToolView(String const& viewId) const;
        DocumentViewInfo const* getDocumentView(String const& viewId) const;

        bool hasToolView(String const& viewId) const;
        bool hasDocumentView(String const& viewId) const;

        // View creation
        std::unique_ptr<View> createToolView(String const& viewId) const;
        std::unique_ptr<View> createDocumentView(String const& viewId) const;

        bool canCreateToolView(String const& viewId) const;
        bool canCreateDocumentView(String const& viewId) const;

        // Document handling
        Vector<DocumentViewInfo> getDocumentViewsForFile(String const& path) const;
        Vector<DocumentViewInfo> getDocumentViewsForExtension(String const& extension) const;
        Vector<DocumentViewInfo> getDocumentViewsForType(TypeId typeId) const;

        bool canHandleDocument(String const& path) const;
        bool canHandleExtension(String const& extension) const;
        bool canHandleType(TypeId typeId) const;

        // Registration callbacks
        CallbackHandle onToolViewRegistered(ToolViewRegisteredCallbackType callback);
        CallbackHandle onToolViewUnregistered(ToolViewUnregisteredCallbackType callback);
        void removeCallback(CallbackHandle handle);
    };
}
