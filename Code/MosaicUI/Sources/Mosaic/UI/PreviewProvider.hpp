#pragma once

#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Core/TypeInfo/TypeInfo.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Data/DataHandle.hpp"
#include "Mosaic/Data/DataType.hpp"
#include "Mosaic/Providers/Provider.hpp"
#include "Mosaic/UI/ImGui.hpp"

#include <functional>

struct ImVec2;

namespace Mosaic::UI
{
    enum class PreviewRenderMode
    {
        Preview,
        Thumbnail,
        ThumbnailLive,
    };

    enum class PreviewBackgroundMode
    {
        Transparent,
        Filled,
        Checkered,
        Slashed,
    };

    class PreviewPanel
    {
    public:
        virtual ~PreviewPanel() = default;

        virtual bool load(Data::DataHandle const& handle) = 0;

        virtual void render(ImVec2 availableSize, UI::PreviewRenderMode renderMode, UI::PreviewBackgroundMode backgroundMode) = 0;
    };

    struct PreviewProviderInfo final
    {
        String id;
        Vector<TypeId> supportedTypes;

        // Factory that creates a preview panel instance
        using CreatePreviewPanel = std::function<std::unique_ptr<PreviewPanel>()>; // Factory for preview panels
        CreatePreviewPanel create;

        MOSAIC_TYPE_INFO(PreviewProviderInfo)
        MOSAIC_FIELD(id)
        MOSAIC_FIELD(supportedTypes)
        MOSAIC_FIELD(create)
    };

    class PreviewProvider final : public Provider
    {
        Vector<PreviewProviderInfo> previews;

    public:
        PreviewProvider() = default;

        explicit PreviewProvider(Vector<PreviewProviderInfo> previews)
            : previews(std::move(previews))
        {
        }

        explicit PreviewProvider(PreviewProviderInfo const& preview)
            : previews{preview}
        {
        }

        void registerContributions() override;
        void unregisterContributions() override;

        MOSAIC_DERIVED_TYPE_INFO(PreviewProvider, Provider)
    };
}
