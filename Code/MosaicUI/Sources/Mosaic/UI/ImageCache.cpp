#include "Mosaic/UI/ImageCache.hpp"

#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/UI/ImageUtilities.hpp"

#include <filesystem>

namespace Mosaic
{
    ImageCache::ImageCache(SystemService* systemService)
        : systemService(systemService)
    {
    }

    ImageCache::~ImageCache()
    {
        clearCache();
    }

    CachedImage const* ImageCache::getImage(String const& imagePath)
    {
        auto iter = imageCache.find(imagePath);
        if (iter != imageCache.end())
        {
            return iter->second.get();
        }

        // Load the image if not cached
        auto cachedImage = loadImageFromFile(imagePath);
        if (cachedImage != nullptr)
        {
            CachedImage const* result = cachedImage.get();
            imageCache[imagePath] = std::move(cachedImage);
            return result;
        }

        return nullptr;
    }

    void ImageCache::preloadImage(String const& imagePath)
    {
        if (!isImageCached(imagePath))
        {
            getImage(imagePath);
        }
    }

    void ImageCache::clearCache()
    {
        imageCache.removeAll();
    }

    bool ImageCache::isImageCached(String const& imagePath) const
    {
        return imageCache.find(imagePath) != imageCache.end();
    }

    void ImageCache::removeImage(String const& imagePath)
    {
        imageCache.remove(imagePath);
    }

    std::unique_ptr<CachedImage> ImageCache::loadImageFromFile(String const& imagePath)
    {
        String const absolutePath = getAbsoluteImagePath(imagePath);

        if (!Mosaic::FileUtilities::exists(Mosaic::Path(absolutePath)))
        {
            return nullptr;
        }

        ImageUtilities::ImageData imageData = ImageUtilities::loadImageFromFile(absolutePath);
        if (imageData.pixels.isEmpty() || imageData.width <= 0 || imageData.height <= 0)
        {
            return nullptr;
        }

        uint32 textureId = ImageUtilities::createGLTexture(imageData);
        if (textureId == 0)
        {
            return nullptr;
        }

        auto cachedImage = std::make_unique<CachedImage>();
        cachedImage->textureId = textureId;
        cachedImage->width = imageData.width;
        cachedImage->height = imageData.height;
        cachedImage->isLoaded = true;

        return cachedImage;
    }

    String ImageCache::getAbsoluteImagePath(String const& imagePath) const
    {
        // If already absolute, return as-is
        if (Mosaic::Path(imagePath).isAbsolute())
        {
            return imagePath;
        }

        // Use SystemService to resolve resource path
        if (systemService != nullptr)
        {
            return systemService->getResourcePath(imagePath);
        }

        return imagePath;
    }
}