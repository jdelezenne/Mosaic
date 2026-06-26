#pragma once

#include "Mosaic/Extensions/Extension.hpp"
#include "Mosaic/UI/ImageUtilities.hpp"

namespace Mosaic
{
    namespace UI
    {
        class ExtensionIcon
        {
        public:
            ExtensionIcon() = default;

            void setFromExtension(Mosaic::ExtensionInfo const& ext);
            void setSource(String const& iconPath, String const& emojiFallback);
            void clear();

            // Returns true if an image was drawn, false if fallback was drawn
            bool draw(float displaySize);

        private:
            ImageUtilities::TextureData texture;
            String path;
            String fallback = "🧩";
        };

        // Convenience helper for one-off drawing without managing an instance
        bool drawExtensionIcon(Mosaic::ExtensionInfo const& ext, float displaySize);
    }
}
