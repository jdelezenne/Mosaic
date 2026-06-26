#include "AsyncImageList.hpp"

#include <thread>

namespace Mosaic
{
    namespace UI
    {
        void AsyncImageList::resize(size_t count)
        {
            std::lock_guard<std::mutex> lock(mutex);
            size_t const oldCount = textures.getCount();
            textures.resize(count);
            imagePaths.resize(count);
            backgroundImages.resize(count);
            loadStarted.resize(count);
            loadComplete.resize(count);

            if (count > oldCount)
            {
                for (size_t i = oldCount; i < count; ++i)
                {
                    loadStarted[i] = false;
                    loadComplete[i] = false;
                }
            }
        }

        void AsyncImageList::clear()
        {
            std::lock_guard<std::mutex> lock(mutex);
            textures.removeAll();
            imagePaths.removeAll();
            backgroundImages.removeAll();
            loadStarted.removeAll();
            loadComplete.removeAll();
        }

        void AsyncImageList::requestLoad(size_t index, String const& imagePath)
        {
            {
                std::lock_guard<std::mutex> lock(mutex);
                if (index >= imagePaths.getCount())
                {
                    return;
                }

                if (imagePath.isEmpty())
                {
                    return;
                }

                // Skip if same path already loading or loaded
                if (imagePaths[index] == imagePath && (loadStarted[index] || (index < textures.getCount() && textures[index].isLoaded())))
                {
                    return;
                }

                imagePaths[index] = imagePath;
                loadStarted[index] = true;
            }

            std::thread(
                [this, index, imagePath]()
                {
                    auto imageData = ImageUtilities::loadImageFromFile(imagePath);
                    std::lock_guard<std::mutex> lock(mutex);

                    if (index < backgroundImages.getCount())
                    {
                        if (!imageData.pixels.isEmpty())
                        {
                            backgroundImages[index] = std::move(imageData);
                        }
                        loadComplete[index] = true;
                    }
                })
                .detach();
        }

        bool AsyncImageList::draw(size_t index, float displaySize, StringView fallbackEmoji)
        {
            std::lock_guard<std::mutex> lock(mutex);
            if (index >= textures.getCount())
            {
                return ImageUtilities::drawImageWithFallback(0, 0, 0, displaySize, fallbackEmoji);
            }

            auto& tex = textures[index];

            if (tex.isLoaded())
            {
                return ImageUtilities::drawImageWithFallback(tex.getId(), tex.getWidth(), tex.getHeight(), displaySize, fallbackEmoji);
            }

            // Try to synchronously ensure texture from file path as a fallback
            if (imagePaths[index].isEmpty())
            {
                if (ImageUtilities::ensureTextureLoaded(tex, imagePaths[index]) && tex.isLoaded())
                {
                    return ImageUtilities::drawImageWithFallback(tex.getId(), tex.getWidth(), tex.getHeight(), displaySize, fallbackEmoji);
                }
            }

            if (loadComplete[index] && !backgroundImages[index].pixels.isEmpty())
            {
                if (ImageUtilities::assignTextureFromImageData(tex, backgroundImages[index]))
                {
                    backgroundImages[index] = ImageUtilities::ImageData{};
                    return ImageUtilities::drawImageWithFallback(tex.getId(), tex.getWidth(), tex.getHeight(), displaySize, fallbackEmoji);
                }
            }

            return ImageUtilities::drawImageWithFallback(0, 0, 0, displaySize, fallbackEmoji);
        }
    }
}
