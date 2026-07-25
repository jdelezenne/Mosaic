#pragma once

#include "Mosaic/Core/Function.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Core/TypeInfo/TypeInfo.hpp"
#include "Ark/Strings/UUID.hpp"
#include "Mosaic/Core/Foundation.hpp"

namespace Mosaic
{
    class SettingsService;

    // Callback type for advanced visibility logic
    using VisibilityCallback = Function<bool()>;

    struct ModuleInfo
    {
    public:
        Ark::UUID id;
        String name;
        String path;

        MOSAIC_TYPE_INFO(ModuleInfo)
        MOSAIC_FIELD(id)
        MOSAIC_FIELD(name)
        MOSAIC_FIELD(path)
    };

    enum class SettingType
    {
        Unknown,
        Boolean,
        Integer,
        Float,
        String,
        StringArray,
        Enum,
        Color,
    };

    enum class DependencyOperator
    {
        Equal,
        NotEqual,
        GreaterThan,
        GreaterOrEqual,
        LessThan,
        LessOrEqual,
    };

    struct SettingDefinition final
    {
        MOSAIC_TYPE_INFO(SettingDefinition)

    public:
        String id;
        String name;
        String description;
        SettingType type;
        String defaultValue;
        String header;
        String section;
        String rendererId;
        String rendererParams;
        bool hidden = false;
        String minValue;
        String maxValue;

        VisibilityCallback visibilityCallback;
        int priority = 0;
        String dependsOn;
        String dependsOnValue;
        DependencyOperator dependsOnOperator = DependencyOperator::Equal;

        Vector<String> enumValues;
        Vector<String> enumLabels;
        TypeId enumTypeId = TypeId::Invalid;

        MOSAIC_FIELD(id)
        MOSAIC_FIELD(name)
        MOSAIC_FIELD(description)
        MOSAIC_FIELD(type)
        MOSAIC_FIELD(defaultValue)
        MOSAIC_FIELD(header)
        MOSAIC_FIELD(section)
        MOSAIC_FIELD(rendererId)
        MOSAIC_FIELD(rendererParams)
        MOSAIC_FIELD(hidden)
        MOSAIC_FIELD(minValue)
        MOSAIC_FIELD(maxValue)
        MOSAIC_FIELD(visibilityCallback)
        MOSAIC_FIELD(priority)
        MOSAIC_FIELD(dependsOn)
        MOSAIC_FIELD(dependsOnValue)
        MOSAIC_FIELD(dependsOnOperator)
        MOSAIC_FIELD(enumValues)
        MOSAIC_FIELD(enumLabels)
        MOSAIC_FIELD(enumTypeId)
    };

    /// @brief Helper functions for working with enum settings
    namespace SettingHelpers
    {
        /// @brief Create a SettingDefinition for an enum type using the TypeRegistry
        template <typename EnumType>
        SettingDefinition createEnumSetting(
            String const& id,
            String const& name,
            EnumType defaultValue,
            String const& description = "",
            String const& header = "",
            String const& section = "")
        {
            static_assert(std::is_enum_v<EnumType>, "EnumType must be an enum");

            SettingDefinition setting;
            setting.id = id;
            setting.name = name;
            setting.description = description;
            setting.header = header;
            setting.section = section;
            setting.type = SettingType::Enum;
            setting.enumTypeId = getTypeId<EnumType>();

            // Set default value as string
            TypeRegistry& registry = TypeRegistry::get();
            if (registry.isEnum<EnumType>())
            {
                TypeId typeId = getTypeId<EnumType>();
                setting.defaultValue = registry.enumValueToString(typeId, static_cast<int64>(defaultValue));
            }
            else
            {
                // Fallback to integer representation
                setting.defaultValue = StringUtilities::toString(static_cast<int>(defaultValue));
            }

            return setting;
        }

        /// @brief Populate enumValues and enumLabels from a registered enum TypeId
        void populateEnumData(SettingDefinition& setting);

        /// @brief Populate enumValues and enumLabels with custom display names
        void populateEnumData(SettingDefinition& setting, Vector<String> const& customLabels);

        /// @brief Check if a SettingDefinition uses the new enum TypeId approach
        bool usesEnumTypeId(SettingDefinition const& setting);

        /// @brief Get enum values from a SettingDefinition (handles both legacy and new approaches)
        Vector<String> getEnumValues(SettingDefinition const& setting);

        /// @brief Get enum labels from a SettingDefinition (handles both legacy and new approaches)
        Vector<String> getEnumLabels(SettingDefinition const& setting);

        /// @brief Create a SettingDefinition for enum flags using TypeRegistry
        template <typename FlagsType>
        SettingDefinition createFlagsSetting(
            String const& id,
            String const& name,
            FlagsType defaultValue,
            String const& description = "",
            String const& header = "",
            String const& section = "")
        {
            static_assert(std::is_enum_v<FlagsType>, "FlagsType must be an enum");

            SettingDefinition setting;
            setting.id = id;
            setting.name = name;
            setting.description = description;
            setting.header = header;
            setting.section = section;
            setting.type = SettingType::Enum; // Flags are a special type of enum
            setting.enumTypeId = getTypeId<FlagsType>();

            // Set default value as string
            TypeRegistry& registry = TypeRegistry::get();
            if (registry.isEnum<FlagsType>())
            {
                TypeId typeId = getTypeId<FlagsType>();
                setting.defaultValue = registry.enumValueToString(typeId, static_cast<int64>(defaultValue));
            }
            else
            {
                // Fallback to integer representation
                setting.defaultValue = StringUtilities::toString(static_cast<int>(defaultValue));
            }

            return setting;
        }

        /// @brief Populate enumValues with individual flags only (for UI selection)
        void populateFlagsData(SettingDefinition& setting);

        /// @brief Check if a SettingDefinition is for flags enum
        bool isFlagsSetting(SettingDefinition const& setting);
    }

    struct SettingsCategory final
    {
        String id;                          // unique identifier for the category
        String name;                        // display name for the category
        String description;                 // optional description
        String iconPath;                    // optional icon path
        int priority = 0;                   // sorting priority (higher = later in list)
        bool hidden = false;                // hidden categories only appear in DEBUG builds when explicitly enabled
        Vector<SettingDefinition> settings; // settings in this category
    };

    struct ExtensionInfo final
    {
        Ark::UUID id; // canonical UUID computed from name
        String name;  // fully-qualified extension name (e.g. Mosaic.Tool.Earth)

        String title; // UI display title
        String version;
        String description;
        String author;

        String path;
        String iconPath;
        String iconEmoji;
        String kit;
        Vector<String> categories;
        Vector<String> dependencies;
        Vector<ModuleInfo> modules;
        Vector<SettingsCategory> settingsCategories;
        bool isBuiltIn = false;
        bool hasMarketplaceManifest = false;

        MOSAIC_TYPE_INFO(ExtensionInfo)
        MOSAIC_FIELD(id)
        MOSAIC_FIELD(name)
        MOSAIC_FIELD(title)
        MOSAIC_FIELD(version)
        MOSAIC_FIELD(description)
        MOSAIC_FIELD(author)
        MOSAIC_FIELD(path)
        MOSAIC_FIELD(iconPath)
        MOSAIC_FIELD(iconEmoji)
        MOSAIC_FIELD(kit)
        MOSAIC_FIELD(categories)
        MOSAIC_FIELD(dependencies)
        MOSAIC_FIELD(modules)
        MOSAIC_FIELD(settingsCategories)
        MOSAIC_FIELD(isBuiltIn)
        MOSAIC_FIELD(hasMarketplaceManifest)
    };
}
