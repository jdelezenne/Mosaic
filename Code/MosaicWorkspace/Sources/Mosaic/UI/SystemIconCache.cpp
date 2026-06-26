#include "Mosaic/UI/SystemIconCache.hpp"
#include "Mosaic/Core/Logging.hpp"

#ifdef __APPLE__
#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>
#endif

#include "Mosaic/Storage/FileUtilities.hpp"

namespace Mosaic
{
    float SystemIconService::getIconSize(SystemIconSize size)
    {
        switch (size)
        {
            case SystemIconSize::Small:
                return 16.0f;
            case SystemIconSize::Medium:
                return 32.0f;
            case SystemIconSize::Large:
                return 48.0f;
            case SystemIconSize::ExtraLarge:
                return 64.0f;
            default:
                return 16.0f;
        }
    }

    String SystemIconService::emojiForType(SystemIconType type) const
    {
        switch (type)
        {
            case SystemIconType::Computer:
                return "🖥️";
            case SystemIconType::Drive:
                return "💽";
            case SystemIconType::Directory:
                return "📁";
            case SystemIconType::File:
                return "📄";
            case SystemIconType::Process:
                return "⚙️";
            case SystemIconType::Home:
                return "🏠";
            case SystemIconType::Desktop:
                return "🖥";
            case SystemIconType::Documents:
                return "📄";
            case SystemIconType::Downloads:
                return "⬇️";
            case SystemIconType::Pictures:
                return "🖼";
            case SystemIconType::Music:
                return "🎵";
            case SystemIconType::Movies:
                return "🎬";
            default:
                return "📄";
        }
    }

    SystemIconService::SystemIconService(SystemService* systemService)
        : systemService(systemService)
    {
    }

    SystemIconService::~SystemIconService()
    {
        finalize();
    }

    bool SystemIconService::initialize()
    {
        initialized = true;
        return true;
    }

    void SystemIconService::finalize()
    {
        for (auto& [key, iconCache] : iconCacheByPath)
        {
            (void)key;
            if (iconCache.textureId != 0)
            {
                glDeleteTextures(1, &iconCache.textureId);
                iconCache.textureId = 0;
            }
        }

        for (auto& [key, iconCache] : iconCacheByType)
        {
            (void)key;
            if (iconCache.textureId != 0)
            {
                glDeleteTextures(1, &iconCache.textureId);
                iconCache.textureId = 0;
            }
        }

        iconCacheByPath.removeAll();
        iconCacheByType.removeAll();
        initialized = false;
    }

    bool SystemIconService::isInitialized() const
    {
        return initialized;
    }

    void SystemIconService::setUseSystemIconsEnabled(bool enabled)
    {
        useSystemIcons = enabled;
    }

    bool SystemIconService::isUseSystemIconsEnabled() const
    {
        return useSystemIcons;
    }

    SystemIconCache const* SystemIconService::getIcon(SystemIconType type, bool useSystemIcons, SystemIconSize size)
    {
        uint64 const key = hashKey(type, size);

        if (!useSystemIcons && !this->useSystemIcons)
        {
            return nullptr;
        }

        auto iter = iconCacheByType.find(key);
        if (iter != iconCacheByType.end())
        {
            return &iter->second;
        }

        SystemIconInfo iconInfo = systemService->getSystemIcon(type, size);
        iconInfo.type = type;
        iconCacheByType.emplace(key, createIconFromSystemIcon(iconInfo));
        return &iconCacheByType.find(key)->second;
    }

    SystemIconCache const* SystemIconService::getIcon(String const& path, bool useSystemIcons, SystemIconSize size)
    {
        uint64 const key = hashKey(path, size);

        if (!useSystemIcons && !this->useSystemIcons)
        {
            return nullptr;
        }

        auto iter = iconCacheByPath.find(key);
        if (iter != iconCacheByPath.end())
        {
            return &iter->second;
        }

        String const norm = Path(path).string();

        auto tryForSize = [&](SystemIconSize requested) -> SystemIconCache const*
        {
            SystemIconInfo iconInfo;
            iconInfo = systemService->getIconByPath(norm, requested);
            iconInfo.type = SystemIconType::File;

            if (iconInfo.handle == nullptr)
            {
                String const extension = Mosaic::Path(norm).extension();
                if (!extension.isEmpty())
                {
                    iconInfo = systemService->getIconByExtension(extension.substring(1), requested);
                    iconInfo.type = SystemIconType::File;
                }
                else if (FileUtilities::isDrivePath(norm))
                {
                    iconInfo = systemService->getSystemIcon(SystemIconType::Drive, requested);
                    iconInfo.type = SystemIconType::Drive;
                }
                else if (FileUtilities::isDirectory(Path(norm)))
                {
                    iconInfo = systemService->getSystemIcon(SystemIconType::Directory, requested);
                    iconInfo.type = SystemIconType::Directory;
                }
            }

            SystemIconCache cached = createIconFromSystemIcon(iconInfo);
            if (cached.isValid && cached.textureId != 0)
            {
                iconCacheByPath.emplace(key, std::move(cached));
                return &iconCacheByPath.find(key)->second;
            }

            return nullptr;
        };

        SystemIconSize candidates[4] = {size, SystemIconSize::Large, SystemIconSize::Medium, SystemIconSize::Small};
        bool seen[4] = {false, false, false, false};

        for (SystemIconSize s : candidates)
        {
            int idx = 0;
            switch (s)
            {
                case SystemIconSize::Small:
                    idx = 3;
                    break;
                case SystemIconSize::Medium:
                    idx = 2;
                    break;
                case SystemIconSize::Large:
                    idx = 1;
                    break;
                case SystemIconSize::ExtraLarge:
                    idx = 0;
                    break;
            }

            if (seen[idx])
            {
                continue;
            }
            seen[idx] = true;
            if (auto* r = tryForSize(s))
            {
                return r;
            }
        }

        return nullptr;
    }

    SystemIconCache SystemIconService::createIconFromSystemIcon(SystemIconInfo const& iconInfo)
    {
        SystemIconCache cachedIcon;
        cachedIcon.type = iconInfo.type;

#if defined(MOSAIC_PLATFORM_WINDOWS)

        if (iconInfo.handle != nullptr)
        {
            HICON const hIcon = static_cast<HICON>(iconInfo.handle);
            int width, height;
            GLuint const textureId = createTextureFromHICON(hIcon, width, height);

            if (textureId != 0)
            {
                cachedIcon.textureId = textureId;
                cachedIcon.width = width;
                cachedIcon.height = height;
                cachedIcon.isValid = true;
                return cachedIcon;
            }
        }

#elif defined(MOSAIC_PLATFORM_MACOS)

        if (iconInfo.handle != nullptr)
        {
            CGImageRef const cgImage = static_cast<CGImageRef>(iconInfo.handle);
            size_t const width = CGImageGetWidth(cgImage);
            size_t const height = CGImageGetHeight(cgImage);

            if (width > 0 && height > 0)
            {
                CGColorSpaceRef const colorSpace = CGColorSpaceCreateDeviceRGB();
                size_t const bytesPerPixel = 4;
                size_t const bytesPerRow = bytesPerPixel * width;
                Vector<uint8> pixels(bytesPerRow * height);

                CGBitmapInfo const bitmapInfo = static_cast<CGBitmapInfo>(kCGImageAlphaPremultipliedLast) | static_cast<CGBitmapInfo>(kCGBitmapByteOrder32Big);
                CGContextRef const context = CGBitmapContextCreate(
                    pixels.asMutablePointer(),
                    static_cast<size_t>(width),
                    static_cast<size_t>(height),
                    8,
                    bytesPerRow,
                    colorSpace,
                    bitmapInfo);

                if (context != nullptr)
                {
                    CGRect const rect = CGRectMake(0, 0, static_cast<CGFloat>(width), static_cast<CGFloat>(height));
                    CGContextClearRect(context, rect);
                    CGContextDrawImage(context, rect, cgImage);

                    GLuint const textureId = createGLTexture(pixels.asPointer(), static_cast<int>(width), static_cast<int>(height));

                    if (textureId != 0)
                    {
                        cachedIcon.textureId = textureId;
                        cachedIcon.width = static_cast<int>(width);
                        cachedIcon.height = static_cast<int>(height);
                        cachedIcon.isValid = true;

                        CGContextRelease(context);
                        CGColorSpaceRelease(colorSpace);
                        CFRelease(cgImage);

                        return cachedIcon;
                    }

                    CGContextRelease(context);
                }

                CGColorSpaceRelease(colorSpace);
                CFRelease(cgImage);
            }
        }

#endif

        return cachedIcon;
    }

    uint64 SystemIconService::hashKey(SystemIconType type, SystemIconSize size) const
    {
        uint64 const a = static_cast<uint64>(type);
        uint64 const b = static_cast<uint64>(size);
        return (a << 32) ^ b;
    }

    uint64 SystemIconService::hashKey(String const& path, SystemIconSize size) const
    {
        std::hash<String> hasher;
        uint64 const h = static_cast<uint64>(hasher(path));
        uint64 const b = static_cast<uint64>(size);
        return (h << 1) ^ b;
    }

    GLuint SystemIconService::createGLTexture(uint8 const* pixels, int width, int height)
    {
        GLuint textureId;
        glGenTextures(1, &textureId);

        if (textureId == 0)
        {
            return 0;
        }

        glBindTexture(GL_TEXTURE_2D, textureId);

        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, 0);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);

        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);

        GLenum const error = glGetError();
        if (error != GL_NO_ERROR)
        {
            MOSAIC_LOG_ERROR("IconCache", "OpenGL error creating texture: {}", error);
            glDeleteTextures(1, &textureId);
            return 0;
        }

        glBindTexture(GL_TEXTURE_2D, 0);
        return textureId;
    }

    void SystemIconService::deleteGLTexture(GLuint textureId)
    {
        if (textureId != 0)
        {
            glDeleteTextures(1, &textureId);
        }
    }

    bool SystemIconService::renderIcon(Icon const& icon)
    {
        if (icon.path.isEmpty() && !icon.type.hasValue())
        {
            return false;
        }

        float const renderSize = icon.size == 0.0f ? getIconSize(icon.iconSize) : icon.size;

        SystemIconCache const* iconCache = nullptr;
        if (!icon.path.isEmpty())
        {
            iconCache = getIcon(icon.path, icon.useSystemIcons, icon.iconSize);
        }
        else
        {
            iconCache = getIcon(icon.type.getValue(), icon.useSystemIcons, icon.iconSize);
        }

        if (iconCache != nullptr && iconCache->isValid && iconCache->textureId != 0)
        {
            ImGui::image(static_cast<ImTextureID>(iconCache->textureId), ImVec2(renderSize, renderSize));
            return true;
        }

        // Fallback: render emoji at requested size using draw-list and reserve space with Dummy
        SystemIconType fallbackType = SystemIconType::File;
        if (icon.type.hasValue())
        {
            fallbackType = icon.type.getValue();
        }
        else if (!icon.path.isEmpty())
        {
            if (FileUtilities::isDrivePath(icon.path))
            {
                fallbackType = SystemIconType::Drive;
            }
            else if (FileUtilities::isDirectory(Path(icon.path)))
            {
                fallbackType = SystemIconType::Directory;
            }
            else
            {
                fallbackType = SystemIconType::File;
            }
        }

        String const fallbackText = emojiForType(fallbackType);

        if (!fallbackText.isEmpty())
        {
            ImVec2 const pos = ImGui::GetCursorScreenPos();
            ImFont* font = ImGui::GetFont();
            ImU32 const color = ImGui::getColorU32(ImGui::Color::Text);
            ImGui::getWindowDrawContext().addText(font, renderSize, pos, color, fallbackText);
            ImGui::dummy(ImVec2(renderSize, renderSize));
            return true;
        }

        return false;
    }

    bool SystemIconService::renderIcon(SystemIconType type, ImVec2 const& pos, float renderSize, SystemIconSize iconSize)
    {
        SystemIconCache const* iconCache = getIcon(type, false, iconSize);
        if (iconCache != nullptr && iconCache->isValid && iconCache->textureId != 0)
        {
            ImGui::getWindowDrawContext().addImage(static_cast<ImTextureID>(iconCache->textureId), pos, ImVec2(renderSize, renderSize));
            return true;
        }

        String const fallbackText = emojiForType(type);

        if (!fallbackText.isEmpty())
        {
            ImFont* font = ImGui::GetFont();
            ImU32 const color = ImGui::getColorU32(ImGui::Color::Text);
            ImGui::getWindowDrawContext().addText(font, renderSize, pos, color, fallbackText);
            return true;
        }

        return false;
    }

    bool SystemIconService::renderIcon(String const& path, ImVec2 const& pos, float renderSize, SystemIconSize iconSize)
    {
        SystemIconCache const* iconCache = getIcon(path, false, iconSize);
        if (iconCache != nullptr && iconCache->isValid && iconCache->textureId != 0)
        {
            ImGui::getWindowDrawContext().addImage(static_cast<ImTextureID>(iconCache->textureId), pos, ImVec2(renderSize, renderSize));
            return true;
        }

        // Fallback: compute type from path and draw emoji
        SystemIconType fallbackType = SystemIconType::File;
        if (FileUtilities::isDrivePath(path))
        {
            fallbackType = SystemIconType::Drive;
        }
        else if (FileUtilities::isDirectory(Path(path)))
        {
            fallbackType = SystemIconType::Directory;
        }
        String const fallbackText = emojiForType(fallbackType);

        if (!fallbackText.isEmpty())
        {
            ImFont* font = ImGui::GetFont();
            ImU32 const color = ImGui::getColorU32(ImGui::Color::Text);
            ImGui::getWindowDrawContext().addText(font, renderSize, pos, color, fallbackText);
            return true;
        }
        return false;
    }

    bool SystemIconService::renderIcon(FileEntry const& file, ImVec2 const& pos, float renderSize, SystemIconSize iconSize)
    {
        return renderIcon(file.path, pos, renderSize, iconSize);
    }
}
