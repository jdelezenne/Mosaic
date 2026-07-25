#pragma once

#include "Mosaic/Core/DirectoryUtilities.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Services/Service.hpp"
#include "Mosaic/Services/SettingsService.hpp"

namespace Mosaic
{
    /// @brief Service providing a dedicated hidden store for per-view and docking/window settings
    class ViewSettingsService final : public Service
    {
    private:
        SettingsService store;
        String filePath;
        bool initialized = false;

    public:
        ViewSettingsService() = default;
        explicit ViewSettingsService(String const& appName)
        {
            filePath = DirectoryUtilities::getAppDataSubdirectory(".user.json", appName);
            store.setFilePath(filePath);
            store.setAutoSave(true);
        }

        bool initialize() override
        {
            if (initialized)
            {
                return true;
            }

            // Load existing file if present; do not register additional defaults here
            store.load();
            initialized = true;
            return true;
        }

        void finalize() override
        {
            if (!initialized)
            {
                return;
            }

            store.save();
            initialized = false;
        }

        bool isInitialized() const override
        {
            return initialized;
        }

        SettingsService* getStore()
        {
            return &store;
        }

        SettingsService const* getStore() const
        {
            return &store;
        }

        String const& getFilePath() const
        {
            return filePath;
        }
    };
}
