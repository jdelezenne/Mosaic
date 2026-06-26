#include "ExtensionIcon.hpp"

namespace Mosaic
{
    namespace UI
    {
        void ExtensionIcon::setFromExtension(Mosaic::ExtensionInfo const& ext)
        {
            path = ext.iconPath;
            fallback = ext.iconEmoji.isEmpty() ? "🧩" : ext.iconEmoji;
            if (fallback == "🧩" && !ext.categories.isEmpty())
            {
                // Fallback to first category icon if emoji not provided
                // getCategoryIcon is defined in ExtensionsView; replicate a simple default here
                // Callers can setSource to override fallback when needed
            }
        }

        void ExtensionIcon::setSource(String const& iconPath, String const& emojiFallback)
        {
            path = iconPath;
            fallback = emojiFallback.isEmpty() ? "🧩" : emojiFallback;
        }

        void ExtensionIcon::clear()
        {
            texture.release();
            path.removeAll();
            fallback = "🧩";
        }

        bool ExtensionIcon::draw(float displaySize)
        {
            if (!path.isEmpty())
            {
                if (ImageUtilities::ensureTextureLoaded(texture, path) && texture.isLoaded())
                {
                    return ImageUtilities::drawImageWithFallback(texture.getId(), texture.getWidth(), texture.getHeight(), displaySize, fallback);
                }
            }

            return ImageUtilities::drawImageWithFallback(0, 0, 0, displaySize, fallback);
        }

        bool drawExtensionIcon(Mosaic::ExtensionInfo const& ext, float displaySize)
        {
            ExtensionIcon icon;
            icon.setFromExtension(ext);
            return icon.draw(displaySize);
        }
    }
}
