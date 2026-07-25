#include "Mosaic/UI/ViewRegistry.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Data/DataService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Storage/Path.hpp"

#include <algorithm>

namespace Mosaic::UI
{
    void ViewRegistry::registerToolView(ToolViewInfo const& info)
    {
        if (info.id.findFirst('@') != String::InvalidIndex)
        {
            MOSAIC_LOG_ERROR("ViewRegistry", "Rejected tool view id containing '@': {}", info.id);
            return;
        }

        toolViews[info.id] = info;
        MOSAIC_LOG_DEBUG("ViewRegistry", "Registered tool view: {}", info.id);

        toolViewRegisteredCallbacks.trigger(info);
    }

    void ViewRegistry::registerDocumentView(DocumentViewInfo const& info)
    {
        if (info.id.findFirst('@') != String::InvalidIndex)
        {
            MOSAIC_LOG_ERROR("ViewRegistry", "Rejected document view id containing '@': {}", info.id);
            return;
        }

        documentViews[info.id] = info;

        MOSAIC_LOG_DEBUG("ViewRegistry", "Registered document view: {}", info.id);
    }

    void ViewRegistry::unregisterToolView(String const& viewId)
    {
        toolViews.remove(viewId);

        MOSAIC_LOG_DEBUG("ViewRegistry", "Unregistered tool view: {}", viewId);

        toolViewUnregisteredCallbacks.trigger(viewId);
    }

    void ViewRegistry::unregisterDocumentView(String const& viewId)
    {
        documentViews.remove(viewId);

        MOSAIC_LOG_DEBUG("ViewRegistry", "Unregistered document view: {}", viewId);
    }

    void ViewRegistry::registerPreviewProvider(PreviewProviderInfo const& info)
    {
        MOSAIC_LOG_DEBUG("ViewRegistry", "Registered preview provider: {}", info.id);

        previewProviders.append(info);
    }

    void ViewRegistry::unregisterPreviewProvider(String const& id)
    {
        auto iter = std::remove_if(
            previewProviders.begin(), previewProviders.end(), [&](PreviewProviderInfo const& p)
            {
                return p.id == StringView(id);
            });
        previewProviders.removeRange(iter, previewProviders.end());

        MOSAIC_LOG_DEBUG("ViewRegistry", "Unregistered preview provider: {}", id);
    }

    Vector<PreviewProviderInfo> ViewRegistry::getPreviewProvidersForType(TypeId typeId) const
    {
        Vector<PreviewProviderInfo> result;
        for (auto const& p : previewProviders)
        {
            for (auto const& t : p.supportedTypes)
            {
                if (t == typeId)
                {
                    result.append(p);
                    break;
                }
            }
        }

        return result;
    }

    Vector<ToolViewInfo> ViewRegistry::getAllToolViews() const
    {
        Vector<ToolViewInfo> result;

        for (auto const& [id, info] : toolViews)
        {
            result.append(info);
        }

        return result;
    }

    Vector<DocumentViewInfo> ViewRegistry::getAllDocumentViews() const
    {
        Vector<DocumentViewInfo> result;

        for (auto const& [id, info] : documentViews)
        {
            result.append(info);
        }

        return result;
    }

    ToolViewInfo const* ViewRegistry::getToolView(String const& viewId) const
    {
        auto const iter = toolViews.find(viewId);
        return (iter != toolViews.end()) ? &iter->second : nullptr;
    }

    DocumentViewInfo const* ViewRegistry::getDocumentView(String const& viewId) const
    {
        auto const iter = documentViews.find(viewId);
        return (iter != documentViews.end()) ? &iter->second : nullptr;
    }

    bool ViewRegistry::hasToolView(String const& viewId) const
    {
        return toolViews.find(viewId) != toolViews.end();
    }

    bool ViewRegistry::hasDocumentView(String const& viewId) const
    {
        return documentViews.find(viewId) != documentViews.end();
    }

    std::unique_ptr<View> ViewRegistry::createToolView(String const& viewId) const
    {
        auto const* info = getToolView(viewId);

        if (info != nullptr && info->createView)
        {
            return info->createView();
        }

        return nullptr;
    }

    std::unique_ptr<View> ViewRegistry::createDocumentView(String const& viewId) const
    {
        auto const* info = getDocumentView(viewId);

        if (info != nullptr && info->createView)
        {
            return info->createView();
        }

        return nullptr;
    }

    bool ViewRegistry::canCreateToolView(String const& viewId) const
    {
        auto const* info = getToolView(viewId);
        return info != nullptr && static_cast<bool>(info->createView);
    }

    bool ViewRegistry::canCreateDocumentView(String const& viewId) const
    {
        auto const* info = getDocumentView(viewId);
        return info != nullptr && static_cast<bool>(info->createView);
    }

    Vector<DocumentViewInfo> ViewRegistry::getDocumentViewsForFile(String const& path) const
    {
        String ext = Path(path).extension();
        return getDocumentViewsForExtension(ext);
    }

    Vector<DocumentViewInfo> ViewRegistry::getDocumentViewsForExtension(String const& extension) const
    {
        auto& dataService = getService<Data::DataService>();
        auto const decoders = dataService.getDecodersForExtension(Data::FileExtension{extension});

        HashSet<TypeId> typeIds;
        for (auto const* decoderInfo : decoders)
        {
            for (auto const& type : decoderInfo->types)
            {
                if (type.extension.isEmpty() || type.extension == Data::FileExtension{extension})
                {
                    typeIds.insert(type.typeId);
                }
            }
        }

        HashSet<String> seen;
        Vector<DocumentViewInfo> result;
        for (auto const typeId : typeIds)
        {
            auto views = getDocumentViewsForType(typeId);
            for (auto const& view : views)
            {
                if (seen.insert(view.id).second)
                {
                    result.append(view);
                }
            }
        }

        return result;
    }

    Vector<DocumentViewInfo> ViewRegistry::getDocumentViewsForType(TypeId typeId) const
    {
        Vector<DocumentViewInfo> result;
        for (auto const& [id, info] : documentViews)
        {
            auto const& types = info.supportedTypes;
            auto iter = std::find_if(types.begin(), types.end(), [&](TypeId const& t)
                                     {
                                         return t == typeId;
                                     });
            if (iter != types.end())
            {
                result.append(info);
            }
        }
        return result;
    }

    bool ViewRegistry::canHandleDocument(String const& path) const
    {
        String ext = Path(path).extension();
        return canHandleExtension(ext);
    }

    bool ViewRegistry::canHandleExtension(String const& extension) const
    {
        return !getDocumentViewsForExtension(extension).isEmpty();
    }

    bool ViewRegistry::canHandleType(TypeId typeId) const
    {
        return !getDocumentViewsForType(typeId).isEmpty();
    }

    CallbackHandle ViewRegistry::onToolViewRegistered(ToolViewRegisteredCallbackType callback)
    {
        return toolViewRegisteredCallbacks.add(callback);
    }

    CallbackHandle ViewRegistry::onToolViewUnregistered(ToolViewUnregisteredCallbackType callback)
    {
        return toolViewUnregisteredCallbacks.add(callback);
    }

    void ViewRegistry::removeCallback(CallbackHandle handle)
    {
        if (handle == INVALID_CALLBACK_HANDLE)
        {
            return;
        }

        // Try to remove from each callback manager
        if (toolViewRegisteredCallbacks.remove(handle) ||
            toolViewUnregisteredCallbacks.remove(handle))
        {
            return; // Successfully removed
        }
    }
}
