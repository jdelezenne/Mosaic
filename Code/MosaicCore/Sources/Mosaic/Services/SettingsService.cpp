#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/Core/ColorConstants.hpp"
#include "Mosaic/Core/ColorConversion.hpp"
#include "Mosaic/Core/DirectoryUtilities.hpp"
#include "Mosaic/Core/StringUtilities.hpp"

#include "Mosaic/Storage/FileUtilities.hpp"

#include <fstream>

namespace Mosaic
{
    using nlohmann::json;

    SettingsService::SettingsService(String const& appName)
    {
        this->appName = appName;
        filePath = DirectoryUtilities::getAppDataSubdirectory("settings.json", appName);
    }

    bool SettingsService::initialize()
    {
        if (initialized)
        {
            return true;
        }

        initialized = true;
        return true;
    }

    void SettingsService::finalize()
    {
        if (!initialized)
        {
            return;
        }

        saveIfNeeded();

        initialized = false;
    }

    static String sanitizePath(String const& path)
    {
        if (path.isEmpty())
        {
            return String("/");
        }

        if (path[0] == '/')
        {
            return path;
        }

        return String("/") + path;
    }

    json::json_pointer SettingsService::toPointer(String const& path)
    {
        return json::json_pointer(sanitizePath(path).stdString());
    }

    json* SettingsService::find(json::json_pointer const& pointerPath)
    {
        if (!root.contains(pointerPath))
        {
            return nullptr;
        }

        return &root.at(pointerPath);
    }

    json const* SettingsService::find(json::json_pointer const& pointerPath) const
    {
        if (!root.contains(pointerPath))
        {
            return nullptr;
        }

        return &root.at(pointerPath);
    }

    bool SettingsService::load(String const& path)
    {
        String const target = path.isEmpty() ? filePath : path;
        if (target.isEmpty())
        {
            return false;
        }

        std::ifstream in(target.stdString());
        if (!in.is_open())
        {
            root = json::object();
            filePath = target;
            isDirty = false;
            return true;
        }

        if (in.peek() == std::ifstream::traits_type::eof())
        {
            root = json::object();
            filePath = target;
            isDirty = false;
            return true;
        }

        in >> root;
        filePath = target;
        isDirty = false;

        return true;
    }

    CallbackHandle SettingsService::addSettingChangedCallback(SettingsPath const& path, SettingChangedCallback callback)
    {
        String const key = path.string();
        auto& delegate = settingChangedDelegates[key];
        CallbackHandle handle = delegate.add(std::move(callback));
        if (handle != INVALID_CALLBACK_HANDLE)
        {
            handleToPath.emplace(handle, key);
        }
        return handle;
    }

    bool SettingsService::removeSettingChangedCallback(CallbackHandle handle)
    {
        auto it = handleToPath.find(handle);
        if (it == handleToPath.end())
        {
            return false;
        }
        String const& key = it->second;
        auto delIt = settingChangedDelegates.find(key);
        bool removed = false;
        if (delIt != settingChangedDelegates.end())
        {
            removed = delIt->second.remove(handle);
            if (delIt->second.isEmpty())
            {
                settingChangedDelegates.remove(delIt);
            }
        }
        handleToPath.remove(it);
        return removed;
    }

    bool SettingsService::saveIfNeeded(String const& path)
    {
        if (isDirty && isAutoSaving)
        {
            return save(path);
        }
        return true;
    }

    void SettingsService::triggerSettingChanged(String const& path)
    {
        auto it = settingChangedDelegates.find(path);
        if (it != settingChangedDelegates.end())
        {
            it->second.trigger();
        }
    }

    bool SettingsService::save(String const& path)
    {
        String const target = path.isEmpty() ? filePath : path;
        if (target.isEmpty())
        {
            return false;
        }

        // Ensure directory exists
        FileUtilities::ensureParentDirectory(Mosaic::Path(target));

        std::ofstream out(target.stdString());
        if (!out.is_open())
        {
            return false;
        }

        try
        {
            // Save raw JSON without filtering defaults
            out << root.dump(4);
            out.close();
            isDirty = false;
            return true;
        }
        catch (...)
        {
            return false;
        }
    }

    void SettingsService::clear()
    {
        root = json::object();
        isDirty = true;
        saveIfNeeded();
    }

    bool SettingsService::contains(SettingsPath const& path) const
    {
        json::json_pointer jp = toPointer(path.string());
        return find(jp) != nullptr;
    }

    bool SettingsService::hasExplicitValue(SettingsPath const& path) const
    {
        json::json_pointer jp = toPointer(path.string());
        auto* node = find(jp);
        return node != nullptr && !node->is_null();
    }

    void SettingsService::remove(SettingsPath const& path)
    {
        json::json_pointer jp = toPointer(path.string());
        try
        {
            // Check if the path exists first
            if (root.contains(jp))
            {
                removeRecursive(jp.to_string());
                isDirty = true;
                triggerSettingChanged(path.string());
                saveIfNeeded();
            }
        }
        catch (...)
        {
            MOSAIC_LOG_WARNING("SettingsService", "Failed to remove settings path '{}': exception thrown", path.string());
        }
    }

    void SettingsService::removeRecursive(String const& pointerStr)
    {
        // Find the last '/' to separate parent from key
        auto const lastSlash = pointerStr.lastIndexOf('/');
        if (lastSlash.hasValue() && lastSlash.getValue() > 0)
        {
            // Split into parent path and key
            String parentPath = pointerStr.substring(0, lastSlash.getValue());
            String key = pointerStr.substring(lastSlash.getValue() + 1);

            // Navigate to parent object and erase the key
            json::json_pointer parentPointer(parentPath.stdString());
            if (root.contains(parentPointer))
            {
                json& parentObj = root.at(parentPointer);
                if (parentObj.is_object())
                {
                    parentObj.erase(key.stdString());

                    // If parent object is now empty, recursively remove it too
                    if (parentObj.empty())
                    {
                        removeRecursive(parentPath);
                    }
                }
            }
        }
        else
        {
            // Root-level key, erase directly
            String key = pointerStr.substring(1);  // Remove leading '/'
            if (root.is_object())
            {
                root.erase(key.stdString());
            }
        }
    }

    void SettingsService::registerSetting(SettingsPath const& path)
    {
        String const pathStr = path.string();
        if (pathStr.isEmpty())
        {
            return;
        }

        definedSettings.insert(pathStr);
    }

    bool SettingsService::isDefined(SettingsPath const& path) const
    {
        String const pathStr = path.string();
        if (definedSettings.find(pathStr) != definedSettings.end())
        {
            return true;
        }

        String lowerPath = StringUtilities::toLower(pathStr);

        for (String const& definedPath : definedSettings)
        {
            String lowerDefined = StringUtilities::toLower(definedPath);

            if (lowerDefined == lowerPath)
            {
                return true;
            }
        }

        return false;
    }

    SettingDefinition SettingsService::getDefinition(SettingsPath const& path) const
    {
        String const pathStr = path.string();

        SettingDefinition definition;
        definition.id = pathStr;
        definition.name = pathStr;

        if (!isDefined(path))
        {
            definition.type = SettingType::Unknown;
            return definition;
        }

        auto typeIt = settingTypes.find(pathStr);
        definition.type = (typeIt != settingTypes.end()) ? typeIt->second : SettingType::Unknown;

        auto defaultIt = defaultValues.find(pathStr);
        if (defaultIt != defaultValues.end())
        {
            definition.defaultValue = defaultIt->second.dump();
        }

        return definition;
    }

    SettingType SettingsService::getSettingType(SettingsPath const& path) const
    {
        String const pathStr = path.string();

        if (!isDefined(path))
        {
            return SettingType::Unknown;
        }

        auto typeIt = settingTypes.find(pathStr);
        return (typeIt != settingTypes.end()) ? typeIt->second : SettingType::Unknown;
    }

    void SettingsService::set(SettingsPath const& path, Mosaic::Color const& value)
    {
        String const pathStr = path.string();
        if (!isDefined(path))
        {
            MOSAIC_LOG_WARNING("SettingsService", "Attempting to set undefined setting: '{}'", pathStr);
            return;
        }

        String colorString = serializeColor(value);
        set<String>(path, colorString);
    }

    Mosaic::Color SettingsService::get(SettingsPath const& path) const
    {
        String const pathStr = path.string();
        if (!isDefined(path))
        {
            MOSAIC_LOG_WARNING("SettingsService", "Attempting to get undefined setting: '{}'", pathStr);
            return {};
        }

        nlohmann::json::json_pointer jp = toPointer(pathStr);
        nlohmann::json const* node = find(jp);

        if (node == nullptr || node->is_null())
        {
            // Use the registered default value
            auto defaultIt = defaultValues.find(pathStr);
            if (defaultIt != defaultValues.end())
            {
                try
                {
                    String defaultString = defaultIt->second.get<String>();
                    return parseColorStringOrName(defaultString, ColorConstants::DimGray);
                }
                catch (nlohmann::json::exception const& e)
                {
                    MOSAIC_LOG_WARNING("SettingsService", "Failed to convert default value for setting '{}': {}", pathStr, e.what());
                    return ColorConstants::DimGray;
                }
            }

            // No registered default found, return default-constructed value
            return ColorConstants::DimGray;
        }

        try
        {
            String colorString = node->get<String>();

            // Use default color from default value if available
            Mosaic::Color defaultColor = ColorConstants::DimGray;
            auto defaultIt = defaultValues.find(pathStr);
            if (defaultIt != defaultValues.end())
            {
                try
                {
                    String defaultString = defaultIt->second.get<String>();
                    defaultColor = parseColorStringOrName(defaultString, ColorConstants::DimGray);
                }
                catch (...)
                {
                    MOSAIC_LOG_WARNING("SettingsService", "Failed to parse default color for setting '{}'", pathStr);
                }
            }

            return parseColorStringOrName(colorString, defaultColor);
        }
        catch (nlohmann::json::exception const& e)
        {
            MOSAIC_LOG_WARNING("SettingsService", "Failed to convert value for setting '{}': {}", pathStr, e.what());
            return ColorConstants::DimGray;
        }
    }

    Mosaic::Color SettingsService::tryGet(SettingsPath const& path, Mosaic::Color const& fallback) const
    {
        if (!isDefined(path))
        {
            return fallback;
        }

        try
        {
            return get(path);
        }
        catch (...)
        {
            return fallback;
        }
    }

    Vector<String> SettingsService::getDefinedSettings() const
    {
        Vector<String> result;
        result.reserve(definedSettings.getCount());
        for (auto const& s : definedSettings)
        {
            result.append(s);
        }
        std::sort(result.begin(), result.end());
        return result;
    }
}
