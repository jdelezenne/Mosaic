#pragma once

#include "Mosaic/Core/Color.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/Storage/Path.hpp"

namespace Mosaic::ExtensionSettings
{
    // All extension settings use the main SettingsService

    /// @brief Compute the full settings path for an extension setting
    /// @param extensionId The extension ID
    /// @param settingPath The setting path within the extension
    /// @return Full settings path
    inline String computePath(String const& extensionName, String const& settingPath)
    {
        return (Mosaic::Path(extensionName) / settingPath).string();
    }

    /// @brief Check if an extension setting exists
    /// @param settingsService The settings service
    /// @param extensionId The extension ID
    /// @param settingPath The setting path within the extension
    /// @return true if the setting exists
    inline bool has(SettingsService* settingsService, String const& extensionName, String const& settingPath)
    {
        if (settingsService == nullptr)
        {
            return false;
        }

        String fullPath = computePath(extensionName, settingPath);
        return settingsService->contains(fullPath);
    }

    /// @brief Get an extension setting value
    /// @param settingsService The settings service
    /// @param extensionId The extension ID
    /// @param settingPath The setting path within the extension
    /// @return The setting value
    template <typename T>
    T get(SettingsService* settingsService, String const& extensionName, String const& settingPath)
    {
        if (settingsService == nullptr)
        {
            return T{};
        }

        String fullPath = computePath(extensionName, settingPath);
        return settingsService->get<T>(fullPath);
    }

    /// @brief Set an extension setting value
    /// @param settingsService The settings service
    /// @param extensionId The extension ID
    /// @param settingPath The setting path within the extension
    /// @param value The value to set
    template <typename T>
    void set(SettingsService* settingsService, String const& extensionName, String const& settingPath, T const& value)
    {
        if (settingsService == nullptr)
        {
            return;
        }

        String fullPath = computePath(extensionName, settingPath);
        settingsService->set<T>(fullPath, value);
    }

    /// @brief Try to get an extension setting value with fallback
    /// @param settingsService The settings service
    /// @param extensionId The extension ID
    /// @param settingPath The setting path within the extension
    /// @param fallback The fallback value if setting doesn't exist or conversion fails
    /// @return The setting value or fallback
    template <typename T>
    T tryGet(SettingsService* settingsService, String const& extensionName, String const& settingPath, T const& fallback)
    {
        if (settingsService == nullptr)
        {
            return fallback;
        }

        String fullPath = computePath(extensionName, settingPath);
        return settingsService->tryGet<T>(fullPath, fallback);
    }

    /// @brief Remove an extension setting
    /// @param settingsService The settings service
    /// @param extensionId The extension ID
    /// @param settingPath The setting path within the extension
    inline void remove(SettingsService* settingsService, String const& extensionName, String const& settingPath)
    {
        if (settingsService == nullptr)
        {
            return;
        }

        String fullPath = computePath(extensionName, settingPath);
        settingsService->remove(fullPath);
    }

    /// @brief Reset an extension setting to its default value
    /// @param settingsService The settings service
    /// @param extensionId The extension ID
    /// @param settingPath The setting path within the extension
    inline void reset(SettingsService* settingsService, String const& extensionName, String const& settingPath)
    {
        if (settingsService == nullptr)
        {
            return;
        }

        String fullPath = computePath(extensionName, settingPath);
        settingsService->reset(fullPath);
    }

    /// @brief Check if an extension setting exists (convenience overload)
    /// @param extensionId The extension ID
    /// @param settingPath The setting path within the extension
    /// @return true if the setting exists
    inline bool has(String const& extensionName, String const& settingPath)
    {
        SettingsService* service = MOSAIC_SERVICE(SettingsService);
        return has(service, extensionName, settingPath);
    }

    /// @brief Get an extension setting value (convenience overload)
    /// @param extensionId The extension ID
    /// @param settingPath The setting path within the extension
    /// @return The setting value
    template <typename T>
    T get(String const& extensionName, String const& settingPath)
    {
        SettingsService* service = MOSAIC_SERVICE(SettingsService);
        return get<T>(service, extensionName, settingPath);
    }

    /// @brief Set an extension setting value (convenience overload)
    /// @param extensionId The extension ID
    /// @param settingPath The setting path within the extension
    /// @param value The value to set
    template <typename T>
    void set(String const& extensionName, String const& settingPath, T const& value)
    {
        SettingsService* service = MOSAIC_SERVICE(SettingsService);
        set<T>(service, extensionName, settingPath, value);
    }

    /// @brief Try to get an extension setting value with fallback (convenience overload)
    /// @param extensionId The extension ID
    /// @param settingPath The setting path within the extension
    /// @param fallback The fallback value if setting doesn't exist or conversion fails
    /// @return The setting value or fallback
    template <typename T>
    T tryGet(String const& extensionName, String const& settingPath, T const& fallback)
    {
        SettingsService* service = MOSAIC_SERVICE(SettingsService);
        return tryGet<T>(service, extensionName, settingPath, fallback);
    }

    /// @brief Remove an extension setting (convenience overload)
    /// @param extensionId The extension ID
    /// @param settingPath The setting path within the extension
    inline void remove(String const& extensionName, String const& settingPath)
    {
        SettingsService* service = MOSAIC_SERVICE(SettingsService);
        remove(service, extensionName, settingPath);
    }

    /// @brief Reset an extension setting to default (convenience overload)
    /// @param extensionId The extension ID
    /// @param settingPath The setting path within the extension
    inline void reset(String const& extensionName, String const& settingPath)
    {
        SettingsService* service = MOSAIC_SERVICE(SettingsService);
        reset(service, extensionName, settingPath);
    }
}

#ifdef MOSAIC_EXTENSION_NAME

namespace Mosaic::ExtensionSettings
{
    // These overloads bake MOSAIC_EXTENSION_NAME into the body. They MUST have
    // internal linkage (static) so each extension dylib keeps its own copy.
    // Plain `inline` emits weak symbols that dyld coalesces across dylibs,
    // which makes one extension's name win for everyone (e.g. Mosaic.TTS/...).

    /// @brief Check if an extension setting exists
    static inline bool has(String const& settingPath)
    {
        SettingsService* service = MOSAIC_SERVICE(SettingsService);
        return has(service, MOSAIC_EXTENSION_NAME, settingPath);
    }

    /// @brief Get an extension setting value
    template <typename T>
    static inline T get(String const& settingPath)
    {
        SettingsService* service = MOSAIC_SERVICE(SettingsService);
        return get<T>(service, MOSAIC_EXTENSION_NAME, settingPath);
    }

    /// @brief Set an extension setting value
    template <typename T>
    static inline void set(String const& settingPath, T const& value)
    {
        SettingsService* service = MOSAIC_SERVICE(SettingsService);
        set<T>(service, MOSAIC_EXTENSION_NAME, settingPath, value);
    }

    /// @brief Try to get an extension setting value with fallback
    template <typename T>
    static inline T tryGet(String const& settingPath, T const& fallback)
    {
        SettingsService* service = MOSAIC_SERVICE(SettingsService);
        return tryGet<T>(service, MOSAIC_EXTENSION_NAME, settingPath, fallback);
    }

    /// @brief Remove an extension setting
    static inline void remove(String const& settingPath)
    {
        SettingsService* service = MOSAIC_SERVICE(SettingsService);
        remove(service, MOSAIC_EXTENSION_NAME, settingPath);
    }

    /// @brief Reset an extension setting to default
    static inline void reset(String const& settingPath)
    {
        SettingsService* service = MOSAIC_SERVICE(SettingsService);
        reset(service, MOSAIC_EXTENSION_NAME, settingPath);
    }

    // Color specializations inherit internal linkage from the primary template above.
    template <>
    inline Mosaic::Color get<Mosaic::Color>(String const& settingPath)
    {
        auto* service = MOSAIC_SERVICE(SettingsService);
        return service->get(SettingsPath(MOSAIC_EXTENSION_NAME "/" + settingPath));
    }

    template <>
    inline void set<Mosaic::Color>(String const& settingPath, Mosaic::Color const& value)
    {
        auto* service = MOSAIC_SERVICE(SettingsService);
        service->set(SettingsPath(MOSAIC_EXTENSION_NAME "/" + settingPath), value);
    }

    /// @brief Execute code with SettingsService
    template <typename Func>
    static inline void with(Func&& func)
    {
        // For with(), use the general settings store
        auto* service = MOSAIC_SERVICE(SettingsService);
        if (service)
        {
            func(service);
        }
    }
}

#endif
