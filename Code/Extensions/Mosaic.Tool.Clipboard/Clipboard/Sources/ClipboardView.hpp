#pragma once

#include "Mosaic/UI/ImageUtilities.hpp"
#include "Mosaic/UI/ToolView.hpp"

namespace Mosaic
{
    class ClipboardService;
    struct ClipboardItem;

    class ClipboardView final : public UI::ToolView
    {
    public:
        ClipboardView();
        ~ClipboardView() override;

        bool initialize() override;

        void finalize() override
        {
        }

    private:
        void renderToolBar() override;
        void renderContent() override;

        std::unique_ptr<ClipboardService> service;
        bool monitoring = true;
        bool newestFirst = true;
        Vector<ClipboardItem> items;
        int selectedIndex = -1;
        // Not used anymore (we render app icon PNG), keep reserved for future
        void* systemIconService = nullptr;
        int kindFilter = 0;  // 0=All, 1=Text,2=Link,3=Email,4=Color,5=Image,6=Files
        String appFilter;    // empty=All apps
        Vector<String> appOptions;
        Vector<String> appOptionIds;  // parallel to appOptions (index 0 is empty for All)

        // Details sidebar state
        bool detailsVisible = false;
        float detailsWidth = 360.0f;  // pixels

        // Cache decoded textures to avoid per-frame GL allocations
        HashMap<String, Mosaic::ImageUtilities::TextureData> appIconCache;
        HashMap<uint64_t, Mosaic::ImageUtilities::TextureData> imageCache;

        static uint64_t hashBytes(Vector<uint8> const& data)
        {
            uint64_t h = 1469598103934665603ull;

            for (uint8 b : data)
            {
                h ^= static_cast<uint64_t>(b);
                h *= 1099511628211ull;
            }

            return h;
        }
    };
}
