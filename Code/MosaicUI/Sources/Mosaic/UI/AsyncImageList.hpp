#pragma once

#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"
#include "Mosaic/UI/ImageUtilities.hpp"

#include <mutex>

namespace Mosaic
{
    namespace UI
    {
        class AsyncImageList
        {
        public:
            AsyncImageList() = default;

            void resize(size_t count);
            void clear();

            void requestLoad(size_t index, String const& imagePath);

            bool draw(size_t index, float displaySize, StringView fallbackEmoji);

        private:
            mutable std::mutex mutex;
            Vector<ImageUtilities::TextureData> textures;
            Vector<String> imagePaths;
            Vector<ImageUtilities::ImageData> backgroundImages;
            Vector<bool> loadStarted;
            Vector<bool> loadComplete;
        };
    }
}
