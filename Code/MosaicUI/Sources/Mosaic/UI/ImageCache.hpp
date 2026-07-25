#pragma once

#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/UI/Common.hpp"

namespace Mosaic
{
    class SystemService;

    struct CachedImage
    {
        uint32 textureId = 0;
        int width = 0;
        int height = 0;
        bool isLoaded = false;

        ~CachedImage()
        {
            if (textureId != 0)
            {
                glDeleteTextures(1, &textureId);
            }
        }
    };

    class ImageCache
    {
    private:
        HashMap<String, std::unique_ptr<CachedImage>> imageCache;
        SystemService* systemService;

    public:
        explicit ImageCache(SystemService* systemService);
        ~ImageCache();

        // Image loading and retrieval
        CachedImage const* getImage(String const& imagePath);
        void preloadImage(String const& imagePath);

        // Cache management
        void clearCache();
        bool isImageCached(String const& imagePath) const;
        void removeImage(String const& imagePath);

        // Statistics
        usize getCacheSize() const
        {
            return imageCache.getCount();
        }

    private:
        std::unique_ptr<CachedImage> loadImageFromFile(String const& imagePath);
        String getAbsoluteImagePath(String const& imagePath) const;
    };
}