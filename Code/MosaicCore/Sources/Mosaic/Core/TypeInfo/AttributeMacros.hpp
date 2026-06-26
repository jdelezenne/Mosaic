#pragma once

#include "Mosaic/Core/TypeInfo/TypeMacros.hpp"

/// @brief Register an attribute for the current type
/// Usage: MOSAIC_TYPE_ATTRIBUTE("displayName", "My Class")
#define MOSAIC_TYPE_ATTRIBUTE(Key, Value)                                                                     \
private:                                                                                                      \
    static inline struct MOSAIC_CONCAT(AttrRegistrar_, __LINE__)                                              \
    {                                                                                                         \
        MOSAIC_CONCAT(AttrRegistrar_, __LINE__)()                                                             \
        {                                                                                                     \
            ::Mosaic::TypeDescriptor* descriptor = ::Mosaic::Internal::getOrCreateTypeDescriptor<ThisType>(); \
            descriptor->attributes[Key] = ::Mosaic::AttributeDescriptor(::Mosaic::String(Key), Value);        \
        }                                                                                                     \
    } MOSAIC_CONCAT(s_attrReg_, __LINE__);

/// @brief Register an attribute for a specific field in the current type
/// Usage: MOSAIC_FIELD_ATTRIBUTE("fieldName", "displayName", "Field Name")
#define MOSAIC_FIELD_ATTRIBUTE(FieldName, Key, Value)                                                             \
private:                                                                                                          \
    namespace                                                                                                     \
    {                                                                                                             \
        static struct MOSAIC_CONCAT(MOSAIC_CONCAT(FieldAttrL_, __LINE__), C_)                                     \
        {                                                                                                         \
            MOSAIC_CONCAT(MOSAIC_CONCAT(FieldAttrL_, __LINE__), C_)()                                             \
            {                                                                                                     \
                ::Mosaic::TypeDescriptor* descriptor = ::Mosaic::Internal::getOrCreateTypeDescriptor<ThisType>(); \
                if (::Mosaic::FieldDescriptor* field = descriptor->findField(::Mosaic::String(#FieldName)))       \
                {                                                                                                 \
                    field->attributes[#Key] = ::Mosaic::AttributeDescriptor(::Mosaic::String(#Key), Value);       \
                }                                                                                                 \
            }                                                                                                     \
        } MOSAIC_CONCAT(MOSAIC_CONCAT(s_fieldAttrL_, __LINE__), C_);                                              \
    }

/// @brief Register an attribute for a specific property in the current type
/// Usage: MOSAIC_PROPERTY_ATTRIBUTE("propertyName", "displayName", "Property Name")
#define MOSAIC_PROPERTY_ATTRIBUTE(PropertyName, Key, Value)                                                        \
private:                                                                                                           \
    static inline struct MOSAIC_CONCAT(PropAttrRegistrar_, __LINE__)                                               \
    {                                                                                                              \
        MOSAIC_CONCAT(PropAttrRegistrar_, __LINE__)()                                                              \
        {                                                                                                          \
            ::Mosaic::TypeDescriptor* descriptor = ::Mosaic::Internal::getOrCreateTypeDescriptor<ThisType>();      \
            if (::Mosaic::PropertyDescriptor* property = descriptor->findProperty(::Mosaic::String(PropertyName))) \
            {                                                                                                      \
                property->attributes[Key] = ::Mosaic::AttributeDescriptor(::Mosaic::String(Key), Value);           \
            }                                                                                                      \
        }                                                                                                          \
    } MOSAIC_CONCAT(s_propAttrReg_, __LINE__);

/// @brief Convenience macros for common attribute patterns
#define MOSAIC_DISPLAY_NAME(DisplayName) \
    MOSAIC_TYPE_ATTRIBUTE("displayName", ::Mosaic::String(DisplayName))

#define MOSAIC_DESCRIPTION(Description) \
    MOSAIC_TYPE_ATTRIBUTE("description", ::Mosaic::String(Description))

#define MOSAIC_FIELD_DISPLAY_NAME(FieldName, DisplayName) \
    MOSAIC_FIELD_ATTRIBUTE(FieldName, displayName, ::Mosaic::String(DisplayName))

#define MOSAIC_FIELD_DESCRIPTION(FieldName, Description) \
    MOSAIC_FIELD_ATTRIBUTE(FieldName, description, ::Mosaic::String(Description))

#define MOSAIC_FIELD_RANGE(FieldName, MinValue, MaxValue) \
    MOSAIC_FIELD_ATTRIBUTE(FieldName, min, MinValue)      \
    MOSAIC_FIELD_ATTRIBUTE(FieldName, max, MaxValue)

#define MOSAIC_PROPERTY_DISPLAY_NAME(PropertyName, DisplayName) \
    MOSAIC_PROPERTY_ATTRIBUTE(#PropertyName, "displayName", ::Mosaic::String(DisplayName))

#define MOSAIC_PROPERTY_DESCRIPTION(PropertyName, Description) \
    MOSAIC_PROPERTY_ATTRIBUTE(#PropertyName, "description", ::Mosaic::String(Description))

/// @brief External attribute macros for enums (since enums can't contain member functions)
/// Usage: MOSAIC_ENUM_ATTRIBUTE(MyEnum, "displayName", "My Enum")
#define MOSAIC_ENUM_ATTRIBUTE(EnumType, Key, Value)                                                               \
    namespace                                                                                                     \
    {                                                                                                             \
        static struct MOSAIC_CONCAT(EnumAttrRegistrar_, __LINE__)                                                 \
        {                                                                                                         \
            MOSAIC_CONCAT(EnumAttrRegistrar_, __LINE__)()                                                         \
            {                                                                                                     \
                ::Mosaic::TypeDescriptor* descriptor = ::Mosaic::Internal::getOrCreateTypeDescriptor<EnumType>(); \
                descriptor->attributes[Key] = ::Mosaic::AttributeDescriptor(::Mosaic::String(Key), Value);        \
            }                                                                                                     \
        } MOSAIC_CONCAT(s_enumAttrReg_, __LINE__);                                                                \
    }

#define MOSAIC_ENUM_DISPLAY_NAME(EnumType, DisplayName) \
    MOSAIC_ENUM_ATTRIBUTE(EnumType, "displayName", ::Mosaic::String(DisplayName))

#define MOSAIC_ENUM_DESCRIPTION(EnumType, Description) \
    MOSAIC_ENUM_ATTRIBUTE(EnumType, "description", ::Mosaic::String(Description))