#include "Mosaic/UI/ImageUtilities.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/UI/Common.hpp"

#include "Mosaic/Storage/FileUtilities.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <fstream>

#include <stb_image.h>

namespace Mosaic
{
    namespace ImageUtilities
    {
        ImageData loadImageFromFile(String const& path)
        {
            ImageData result;
            if (!FileUtilities::exists(Path(path)))
            {
                return result;
            }

            int width, height, channels;
            uint8* data = stbi_load(path.asPointer(), &width, &height, &channels, 0);

            if (data == nullptr)
            {
                MOSAIC_LOG_ERROR("ImageUtilities", "Failed to load image: {} - {}", path, stbi_failure_reason());
                return result;
            }

            result.width = width;
            result.height = height;
            result.channels = channels;

            // Convert to RGBA if needed
            if (channels == 4)
            {
                // Already RGBA
                result.pixels.resize(width * height * 4);
                std::memcpy(result.pixels.asMutablePointer(), data, result.pixels.getCount());
            }
            else
            {
                // Convert to RGBA
                result.pixels.resize(width * height * 4);
                for (int i = 0; i < width * height; ++i)
                {
                    uint8 r = 0, g = 0, b = 0, a = 255;

                    if (channels == 1)
                    {
                        r = g = b = data[i];
                    }
                    else if (channels == 2)
                    {
                        r = g = b = data[i * 2];
                        a = data[i * 2 + 1];
                    }
                    else if (channels == 3)
                    {
                        r = data[i * 3];
                        g = data[i * 3 + 1];
                        b = data[i * 3 + 2];
                    }

                    result.pixels[i * 4] = r;
                    result.pixels[i * 4 + 1] = g;
                    result.pixels[i * 4 + 2] = b;
                    result.pixels[i * 4 + 3] = a;
                }
            }

            stbi_image_free(data);
            MOSAIC_LOG_DEBUG("ImageUtilities", "Loaded image: {} ({}x{}, {} channels)", path, width, height, channels);

            return result;
        }

        ImageData loadImageFromMemory(uint8 const* data, size_t size)
        {
            ImageData result;

            if (data == nullptr || size == 0)
            {
                return result;
            }

            int width, height, channels;
            uint8* imageData = stbi_load_from_memory(data, static_cast<int>(size), &width, &height, &channels, 0);

            if (imageData == nullptr)
            {
                MOSAIC_LOG_ERROR("ImageUtilities", "Failed to load image from memory - {}", stbi_failure_reason());
                return result;
            }

            result.width = width;
            result.height = height;
            result.channels = channels;

            // Convert to RGBA if needed (same logic as loadImageFromFile)
            if (channels == 4)
            {
                result.pixels.resize(width * height * 4);
                std::memcpy(result.pixels.asMutablePointer(), imageData, result.pixels.getCount());
            }
            else
            {
                result.pixels.resize(width * height * 4);
                for (int i = 0; i < width * height; ++i)
                {
                    uint8 r = 0, g = 0, b = 0, a = 255;

                    if (channels == 1)
                    {
                        r = g = b = imageData[i];
                    }
                    else if (channels == 2)
                    {
                        r = g = b = imageData[i * 2];
                        a = imageData[i * 2 + 1];
                    }
                    else if (channels == 3)
                    {
                        r = imageData[i * 3];
                        g = imageData[i * 3 + 1];
                        b = imageData[i * 3 + 2];
                    }

                    result.pixels[i * 4] = r;
                    result.pixels[i * 4 + 1] = g;
                    result.pixels[i * 4 + 2] = b;
                    result.pixels[i * 4 + 3] = a;
                }
            }

            stbi_image_free(imageData);

            return result;
        }

        uint32 createGLTexture(ImageData const& imageData)
        {
            if (imageData.pixels.isEmpty() || imageData.width <= 0 || imageData.height <= 0)
            {
                return 0;
            }

            GLuint textureId;
            glGenTextures(1, &textureId);

            if (textureId == 0)
            {
                return 0;
            }

            glBindTexture(GL_TEXTURE_2D, textureId);

            // Set texture parameters
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

            // Upload texture data (assuming RGBA format)
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, imageData.width, imageData.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, imageData.pixels.asPointer());

            // Check for errors
            GLenum const error = glGetError();
            if (error != GL_NO_ERROR)
            {
                MOSAIC_LOG_ERROR("ImageUtilities", "OpenGL error creating texture: {}", error);
                glDeleteTextures(1, &textureId);
                return 0;
            }

            glBindTexture(GL_TEXTURE_2D, 0);
            return textureId;
        }

        bool drawImageWithFallback(uint32 textureId, int imageWidth, int imageHeight, float displaySize, StringView fallbackEmoji)
        {
            if (textureId != 0 && imageWidth > 0 && imageHeight > 0)
            {
                // Calculate display dimensions while preserving aspect ratio
                float drawW = displaySize;
                float drawH = displaySize;

                float const aspect = static_cast<float>(imageWidth) / static_cast<float>(imageHeight);
                if (aspect >= 1.0f)
                {
                    drawH = drawW / aspect;
                }
                else
                {
                    drawW = drawH * aspect;
                }

                ImGui::Image(reinterpret_cast<void*>(static_cast<intptr_t>(textureId)), ImVec2(drawW, drawH));
                return true;
            }
            else
            {
                // Draw fallback emoji
                ImGui::DrawContext drawList = ImGui::getWindowDrawContext();
                ImFont* font = ImGui::GetFont();
                ImVec2 const iconPos = ImGui::GetCursorScreenPos();
                drawList.addText(font, displaySize, iconPos, IM_COL32(255, 255, 255, 255), fallbackEmoji);
                ImGui::dummy(ImVec2(displaySize, displaySize));
                return false;
            }
        }

        void TextureData::release()
        {
            if (textureId != 0)
            {
                glDeleteTextures(1, &textureId);

                textureId = 0;
                width = 0;
                height = 0;
            }
            loadFailed = false;
        }

        bool ensureTextureLoaded(TextureData& cached, String const& path)
        {
            if (cached.getId() != 0)
            {
                return true;
            }

            if (cached.loadFailed)
            {
                return false;
            }

            if (path.isEmpty())
            {
                return false;
            }

            auto imageData = loadImageFromFile(path);
            if (imageData.pixels.isEmpty())
            {
                cached.loadFailed = true;
                return false;
            }

            uint32 textureId = createGLTexture(imageData);
            if (textureId == 0)
            {
                cached.loadFailed = true;
                return false;
            }

            cached.textureId = textureId;
            cached.width = imageData.width;
            cached.height = imageData.height;
            cached.loadFailed = false;
            return true;
        }

        bool assignTextureFromImageData(TextureData& cached, ImageData const& imageData)
        {
            if (imageData.pixels.isEmpty() || imageData.width <= 0 || imageData.height <= 0)
            {
                return false;
            }

            uint32 textureId = createGLTexture(imageData);
            if (textureId == 0)
            {
                return false;
            }

            cached.release();
            cached.textureId = textureId;
            cached.width = imageData.width;
            cached.height = imageData.height;
            cached.loadFailed = false;
            return true;
        }

        // Animated GIF support implementation
        AnimatedGifData loadAnimatedGif(String const& path)
        {
            AnimatedGifData result;
            if (!FileUtilities::exists(Path(path)))
            {
                return result;
            }

            // Read whole file into memory (required for stbi_load_gif_from_memory)
            std::ifstream in(std::string(path), std::ios::binary);
            if (!in)
            {
                return result;
            }
            Vector<uint8> buffer((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            if (buffer.isEmpty())
            {
                return result;
            }

            int* delays = nullptr;  // hundredths of a second
            int width = 0, height = 0, frames = 0, comp = 0;
            stbi_uc* data = stbi_load_gif_from_memory(
                reinterpret_cast<stbi_uc const*>(buffer.asMutablePointer()), static_cast<int>(buffer.getCount()), &delays, &width, &height, &frames, &comp, 4);

            if (data == nullptr || frames <= 0 || width <= 0 || height <= 0)
            {
                if (data)
                {
                    stbi_image_free(data);
                }
                MOSAIC_LOG_ERROR("ImageUtilities", "Failed to load GIF: {} - {}", path, stbi_failure_reason());
                return result;
            }

            // Each frame is width*height*4 bytes (requested comp=4)
            size_t frameStride = static_cast<size_t>(width) * static_cast<size_t>(height) * 4u;
            result.width = width;
            result.height = height;
            result.loop = true;
            result.totalDurationMs = 0;
            result.frames.reserve(static_cast<size_t>(frames));

            for (int i = 0; i < frames; ++i)
            {
                AnimatedFrame frame;
                frame.width = width;
                frame.height = height;
                frame.pixels.resize(frameStride);
                std::memcpy(frame.pixels.asMutablePointer(), data + static_cast<size_t>(i) * frameStride, frameStride);

                // Convert stb_image delay from hundredths of a second to milliseconds
                int delayRaw = (delays != nullptr) ? delays[i] : 0;  // hundredths of a second
                frame.delayMs = delayRaw * 10;                       // convert to milliseconds
                result.totalDurationMs += frame.delayMs;
                result.frames.append(std::move(frame));
            }

            stbi_image_free(data);
            if (delays)
            {
                free(delays);
            }

            MOSAIC_LOG_DEBUG("ImageUtilities", "Loaded GIF: {} ({}x{}, {} frames, total {} ms)", path, width, height, frames, result.totalDurationMs);
            return result;
        }

        // AnimatedTextureData implementation
        AnimatedTextureData::AnimatedTextureData(AnimatedTextureData&& other)
            : textureIds(std::move(other.textureIds))
            , frameDelays(std::move(other.frameDelays))
            , width(other.width)
            , height(other.height)
            , loop(other.loop)
        {
            other.width = 0;
            other.height = 0;
            other.loop = true;
        }

        AnimatedTextureData& AnimatedTextureData::operator=(AnimatedTextureData&& other)
        {
            if (this != &other)
            {
                release();
                textureIds = std::move(other.textureIds);
                frameDelays = std::move(other.frameDelays);
                width = other.width;
                height = other.height;
                loop = other.loop;
                other.width = 0;
                other.height = 0;
                other.loop = true;
            }

            return *this;
        }

        AnimatedTextureData::~AnimatedTextureData()
        {
            release();
        }

        void AnimatedTextureData::release()
        {
            for (uint32 textureId : textureIds)
            {
                if (textureId != 0)
                {
                    glDeleteTextures(1, &textureId);
                }
            }
            textureIds.removeAll();
            frameDelays.removeAll();
            width = 0;
            height = 0;
            loop = true;
        }

        uint32 AnimatedTextureData::getFrameTexture(size_t frameIndex) const
        {
            if (frameIndex >= textureIds.getCount())
            {
                return 0;
            }

            return textureIds[frameIndex];
        }

        int AnimatedTextureData::getFrameDelayMs(size_t frameIndex) const
        {
            if (frameIndex >= frameDelays.getCount())
            {
                return 100;  // Default delay
            }

            return frameDelays[frameIndex];
        }

        bool ensureAnimatedTextureLoaded(AnimatedTextureData& cached, String const& path)
        {
            if (cached.isLoaded())
            {
                return true;
            }

            if (path.isEmpty())
            {
                return false;
            }

            auto gifData = loadAnimatedGif(path);
            if (gifData.frames.isEmpty())
            {
                return false;
            }

            cached.width = gifData.width;
            cached.height = gifData.height;
            cached.loop = gifData.loop;
            cached.textureIds.reserve(gifData.frames.getCount());
            cached.frameDelays.reserve(gifData.frames.getCount());

            bool success = true;

            for (const auto& frame : gifData.frames)
            {
                ImageData imageData;
                imageData.width = frame.width;
                imageData.height = frame.height;
                imageData.channels = 4;
                imageData.pixels = frame.pixels;

                uint32 textureId = createGLTexture(imageData);
                if (textureId == 0)
                {
                    success = false;
                    break;
                }

                cached.textureIds.append(textureId);
                cached.frameDelays.append(frame.delayMs);
            }

            if (!success)
            {
                cached.release();
                return false;
            }

            return true;
        }
    }
}
