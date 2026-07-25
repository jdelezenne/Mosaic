#pragma once

#include "Mosaic/Core/CallbackManager.hpp"
#include "Mosaic/Core/Color.hpp"
#include "Mosaic/Core/HashMap.hpp"
#include "Mosaic/Core/HashSet.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Core/TypeInfo/TypeInfo.hpp"
#include "Mosaic/Core/TypeInfo/TypeRegistry.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Extensions/Extension.hpp"
#include "Mosaic/Services/Service.hpp"
#include "Mosaic/Services/SettingsPath.hpp"

#include <type_traits>

#include <nlohmann/json.hpp>

namespace Mosaic
{
    class Color;
}

namespace Mosaic
{
    // Simple JSON-backed settings store using slash-separated paths for keys
    class SettingsService final : public Service
    {
    private:
        bool initialized = false;
        nlohmann::json root;
        String filePath;
        String appName = "Mosaic";
        bool isDirty = false;
        bool isAutoSaving = false;
        HashSet<String> definedSettings;
        HashMap<String, nlohmann::json> defaultValues;
        HashMap<String, SettingType> settingTypes;

    public:
        SettingsService() = default;
        explicit SettingsService(String const& appName);
        ~SettingsService() = default;

        // IService interface
        bool initialize() override;
        void finalize() override;
        bool isInitialized() const override
        {
            return initialized;
        }

        // File path accessors
        void setFilePath(String const& path)
        {
            filePath = path;
        }

        String const& getFilePath() const
        {
            return filePath;
        }

        String const& getAppName() const
        {
            return appName;
        }

        // Load/save from disk. If path is empty, uses current filePath
        bool load(String const& path = "");
        bool save(String const& path = "");

        void clear();

        bool contains(SettingsPath const& path) const;
        void remove(SettingsPath const& path);

        bool hasExplicitValue(SettingsPath const& path) const;

        // Auto-save management
        bool getAutoSave() const
        {
            return isAutoSaving;
        }
        void setAutoSave(bool enabled)
        {
            isAutoSaving = enabled;
        }

        void registerSetting(SettingsPath const& path);

        template <typename T>
        void registerSetting(SettingsPath const& path, T const& defaultValue = T{})
        {
            registerSetting(path);

            defaultValues[path.string()] = defaultValue;
            settingTypes[path.string()] = getSettingTypeFor<T>();
        }

        bool isDefined(SettingsPath const& path) const;

        SettingDefinition getDefinition(SettingsPath const& path) const;
        SettingType getSettingType(SettingsPath const& path) const;

        void reset(SettingsPath const& path)
        {
            if (!isDefined(path))
            {
                MOSAIC_LOG_WARNING("SettingsService", "Attempting to reset undefined setting: '{}'", path.string());
                return;
            }

            nlohmann::json::json_pointer pointer = toPointer(path.string());
            root[pointer] = nullptr;
            isDirty = true;
            triggerSettingChanged(path.string());
            saveIfNeeded();
        }

        // Direct JSON setter to avoid template instantiation issues for complex types
        void set(SettingsPath const& path, nlohmann::json const& value)
        {
            String const pathStr = path.string();
            if (!isDefined(path))
            {
                MOSAIC_LOG_WARNING("SettingsService", "Attempting to set undefined setting: '{}'", pathStr);
                return;
            }

            nlohmann::json::json_pointer pointer = toPointer(pathStr);

            nlohmann::json const* currentNode = find(pointer);
            if (currentNode != nullptr && *currentNode == value)
            {
                return;
            }

            root[pointer] = value;
            isDirty = true;
            triggerSettingChanged(path.string());
            saveIfNeeded();
        }

        template <typename T>
        typename std::enable_if_t<!std::is_enum_v<T> && !std::is_same_v<T, Mosaic::Color>, void>
        set(SettingsPath const& path, T const& value)
        {
            String const pathStr = path.string();
            if (!isDefined(path))
            {
                MOSAIC_LOG_WARNING("SettingsService", "Attempting to set undefined setting: '{}'", pathStr);
                return;
            }

            nlohmann::json::json_pointer pointer = toPointer(pathStr);
            nlohmann::json newValueJson = value;

            // Check if the current value is already the same as the new value
            nlohmann::json const* currentNode = find(pointer);
            if (currentNode != nullptr && *currentNode == newValueJson)
            {
                // Value is already set to this value, no change needed
                return;
            }

            // Check if we have a default value for this setting
            auto defaultIt = defaultValues.find(pathStr);
            if (defaultIt != defaultValues.end())
            {
                // Compare the new value with the default value
                if (newValueJson == defaultIt->second)
                {
                    // Value matches default, remove the setting instead of storing it
                    remove(path);
                    return;
                }
            }
            else if (newValueJson.is_array() && newValueJson.empty())
            {
                // Automatically strip empty arrays as they represent the default state
                remove(path);
                return;
            }

            root[pointer] = newValueJson;
            isDirty = true;
            triggerSettingChanged(path.string());
            saveIfNeeded();
        }

        template <typename T>
        typename std::enable_if_t<!std::is_enum_v<T> && !std::is_same_v<T, Mosaic::Color>, T>
        get(SettingsPath const& path) const
        {
            String const pathStr = path.string();
            if (!isDefined(path))
            {
                MOSAIC_LOG_WARNING("SettingsService", "Attempting to get undefined setting: '{}'", pathStr);
                return {};
            }

            nlohmann::json::json_pointer pointer = toPointer(pathStr);
            nlohmann::json const* node = find(pointer);

            if (node == nullptr || node->is_null())
            {
                // Use the registered default value
                auto defaultIt = defaultValues.find(pathStr);
                if (defaultIt != defaultValues.end())
                {
                    try
                    {
                        return defaultIt->second.get<T>();
                    }
                    catch (nlohmann::json::exception const& e)
                    {
                        MOSAIC_LOG_WARNING("SettingsService", "Failed to convert default value for setting '{}': {}", pathStr, e.what());
                        return T{};
                    }
                }

                // No registered default found, return default-constructed value
                return T{};
            }

            try
            {
                return node->get<T>();
            }
            catch (nlohmann::json::exception const& e)
            {
                MOSAIC_LOG_WARNING("SettingsService", "Failed to convert value for setting '{}': {}", pathStr, e.what());
                return T{};
            }
        }

        template <typename T>
        typename std::enable_if_t<!std::is_enum_v<T> && !std::is_same_v<T, Mosaic::Color>, T>
        tryGet(SettingsPath const& path, T const& fallback) const
        {
            if (!isDefined(path))
            {
                return fallback;
            }

            try
            {
                return get<T>(path);
            }
            catch (...)
            {
                return fallback;
            }
        }

        // Enum-specific template specializations
        template <typename T>
        typename std::enable_if_t<std::is_enum_v<T>, void>
        set(SettingsPath const& path, T const& value)
        {
            TypeRegistry& registry = TypeRegistry::get();
            if (registry.isEnum<T>())
            {
                // Convert enum to string using the registered enum info
                TypeId typeId = getTypeId<T>();
                String enumStr = registry.enumValueToString(typeId, static_cast<int64>(value));
                set<String>(path, enumStr);
            }
            else
            {
                MOSAIC_LOG_WARNING("SettingsService", "Enum type '{}' not registered with TypeRegistry for setting '{}'", getTypeName<T>(), path.string());
                // Fallback to raw integer value
                set<int>(path, static_cast<int>(value));
            }
        }

        template <typename T>
        typename std::enable_if_t<std::is_enum_v<T>, T>
        get(SettingsPath const& path) const
        {
            String const pathStr = path.string();
            if (!isDefined(path))
            {
                MOSAIC_LOG_WARNING("SettingsService", "Attempting to get undefined setting: '{}'", pathStr);
                return {};
            }

            TypeRegistry& registry = TypeRegistry::get();
            if (registry.isEnum<T>())
            {
                // Try to get as string first (preferred storage format)
                try
                {
                    String enumStr = get<String>(path);

                    if (!enumStr.isEmpty())
                    {
                        TypeId typeId = getTypeId<T>();
                        auto maybeValue = registry.enumStringToValue(typeId, enumStr);
                        if (maybeValue.hasValue())
                        {
                            return static_cast<T>(maybeValue.getValue());
                        }
                        MOSAIC_LOG_WARNING("SettingsService", "Invalid enum value '{}' for setting '{}'", enumStr, pathStr);
                    }
                }
                catch (...)
                {
                    // Fall through to try integer approach
                }

                // Fallback: try to get as integer
                int intValue = get<int>(path);
                return static_cast<T>(intValue);
            }
            else
            {
                MOSAIC_LOG_WARNING("SettingsService", "Enum type '{}' not registered with TypeRegistry for setting '{}'", getTypeName<T>(), pathStr);
                // Fallback to raw integer value
                return static_cast<T>(get<int>(path));
            }
        }

        template <typename T>
        typename std::enable_if_t<std::is_enum_v<T>, T>
        tryGet(SettingsPath const& path, T const& fallback) const
        {
            if (!isDefined(path))
            {
                return fallback;
            }

            try
            {
                return get<T>(path);
            }
            catch (...)
            {
                return fallback;
            }
        }

        // Color-specific template specializations
        void set(SettingsPath const& path, Mosaic::Color const& value);
        Mosaic::Color get(SettingsPath const& path) const;
        Mosaic::Color tryGet(SettingsPath const& path, Mosaic::Color const& fallback) const;

        // Raw JSON access (read-only)
        nlohmann::json const& data() const
        {
            return root;
        }

        Vector<String> getDefinedSettings() const;

        /// Alias for a callback invoked when a specific setting changes
        using SettingChangedCallback = std::function<void()>;

        /// Register a callback for changes to a specific settings path
        CallbackHandle addSettingChangedCallback(SettingsPath const& path, SettingChangedCallback callback);

        /// Remove a previously registered settings change callback by handle
        bool removeSettingChangedCallback(CallbackHandle handle);

    private:
        static nlohmann::json::json_pointer toPointer(String const& path);
        nlohmann::json* find(nlohmann::json::json_pointer const& pointerPath);
        nlohmann::json const* find(nlohmann::json::json_pointer const& pointerPath) const;

        // Recursive removal that cleans up empty parent objects
        void removeRecursive(String const& pointerStr);

        bool saveIfNeeded(String const& path = "");

        // Filter out settings that match their defaults
        nlohmann::json filterDefaults(nlohmann::json const& input) const;

        // Type deduction helper
        template <typename T>
        SettingType getSettingTypeFor() const
        {
            if constexpr (std::is_same_v<T, bool>)
            {
                return SettingType::Boolean;
            }
            else if constexpr (std::is_same_v<T, int>)
            {
                return SettingType::Integer;
            }
            else if constexpr (std::is_same_v<T, float>)
            {
                return SettingType::Float;
            }
            else if constexpr (std::is_same_v<T, String>)
            {
                return SettingType::String;
            }
            else if constexpr (std::is_same_v<T, Vector<String>>)
            {
                return SettingType::StringArray;
            }
            else if constexpr (std::is_same_v<T, Mosaic::Color>)
            {
                return SettingType::Color;
            }
            else if constexpr (std::is_enum_v<T>)
            {
                return SettingType::Enum;
            }
            else
            {
                return SettingType::Unknown;
            }
        }

        void triggerSettingChanged(String const& path);

        HashMap<String, Delegate<void()>> settingChangedDelegates;
        HashMap<CallbackHandle, String> handleToPath;
    };
}
