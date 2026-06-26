#pragma once

#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/Service.hpp"
#include "Mosaic/Storage/FileEntry.hpp"
#include "Mosaic/UI/Common.hpp"

namespace Mosaic
{
    struct SystemIconCache final
    {
        bool isValid = false;
        SystemIconType type = SystemIconType::File;

        GLuint textureId = 0;
        int width = 0;
        int height = 0;

        SystemIconCache() = default;

        SystemIconCache(SystemIconCache const&) = delete;
        SystemIconCache& operator=(SystemIconCache const&) = delete;

        SystemIconCache(SystemIconCache&& other) noexcept
            : isValid(other.isValid)
            , type(other.type)
            , textureId(other.textureId)
            , width(other.width)
            , height(other.height)
        {
            other.isValid = false;
            other.textureId = 0;
            other.width = 0;
            other.height = 0;
        }

        SystemIconCache& operator=(SystemIconCache&& other) noexcept
        {
            if (this != &other)
            {
                if (textureId != 0)
                {
                    glDeleteTextures(1, &textureId);
                }
                isValid = other.isValid;
                type = other.type;
                textureId = other.textureId;
                width = other.width;
                height = other.height;

                other.isValid = false;
                other.textureId = 0;
                other.width = 0;
                other.height = 0;
            }

            return *this;
        }

        ~SystemIconCache()
        {
            if (textureId != 0)
            {
                glDeleteTextures(1, &textureId);
                textureId = 0;
            }
        }
    };

    class SystemIconService final : public Service
    {
    private:
        SystemService* systemService = nullptr;
        bool initialized = false;
        bool useSystemIcons = true;

        HashMap<uint64, SystemIconCache> iconCacheByPath;
        HashMap<uint64, SystemIconCache> iconCacheByType;

    public:
        static float getIconSize(SystemIconSize size);
        explicit SystemIconService(SystemService* systemService);
        ~SystemIconService() override;

        bool initialize() override;
        void finalize() override;
        bool isInitialized() const override;

        void setUseSystemIconsEnabled(bool enabled);
        bool isUseSystemIconsEnabled() const;

        SystemIconCache const* getIcon(SystemIconType type, bool useSystemIcons = false, SystemIconSize size = SystemIconSize::Small);
        SystemIconCache const* getIcon(String const& path, bool useSystemIcons = false, SystemIconSize size = SystemIconSize::Small);

        struct Icon final
        {
            String path;
            Optional<SystemIconType> type;

            float size = 0.0f;
            bool useSystemIcons = false;
            SystemIconSize iconSize = SystemIconSize::Small;
        };

        bool renderIcon(Icon const& icon);

        bool renderIcon(SystemIconType type, ImVec2 const& pos, float renderSize, SystemIconSize iconSize = SystemIconSize::Small);
        bool renderIcon(String const& path, ImVec2 const& pos, float renderSize, SystemIconSize iconSize = SystemIconSize::Small);

        bool renderIcon(FileEntry const& file, ImVec2 const& pos, float renderSize, SystemIconSize iconSize = SystemIconSize::Small);

    private:
        SystemIconCache createIconFromSystemIcon(SystemIconInfo const& iconInfo);
        String emojiForType(SystemIconType type) const;

        uint64 hashKey(SystemIconType type, SystemIconSize size) const;
        uint64 hashKey(String const& path, SystemIconSize size) const;

        GLuint createGLTexture(uint8 const* data, int width, int height);
        void deleteGLTexture(GLuint textureId);
    };
}
