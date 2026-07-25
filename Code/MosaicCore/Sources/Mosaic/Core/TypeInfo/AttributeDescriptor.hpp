#pragma once

#include "Mosaic/Core/HashMap.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Core/Types.hpp"

#include <variant>

namespace Mosaic
{
    /// @brief Variant type for attribute values
    using AttributeValue = std::variant<
        bool,
        int32,
        int64,
        float,
        double,
        String>;

    /// @brief Descriptor for a single attribute (key-value pair)
    struct AttributeDescriptor final
    {
        String key;
        AttributeValue value;
        String description;

        AttributeDescriptor(String key, AttributeValue value, String description = {})
            : key(std::move(key))
            , value(std::move(value))
            , description(std::move(description))
        {
        }

        /// @brief Get the value as a specific type
        template <typename T>
        T getValue() const
        {
            if constexpr (std::is_same_v<T, String>)
            {
                if (auto const* str = std::get_if<String>(&value))
                {
                    return *str;
                }
                return {};
            }
            else
            {
                if (auto const* val = std::get_if<T>(&value))
                {
                    return *val;
                }
                return T{};
            }
        }

        /// @brief Get the value as a string representation
        String getValueAsString() const
        {
            return std::visit([](auto const& val) -> String
                              {
                                  using T = std::decay_t<decltype(val)>;
                                  if constexpr (std::is_same_v<T, String>)
                                  {
                                      return val;
                                  }
                                  else if constexpr (std::is_same_v<T, bool>)
                                  {
                                      return val ? "true" : "false";
                                  }
                                  else
                                  {
                                      return StringUtilities::toString(val);
                                  }
                              },
                              value);
        }

        /// @brief Check if the attribute has a specific type
        template <typename T>
        bool hasType() const
        {
            return std::holds_alternative<T>(value);
        }
    };

    /// @brief Collection of attributes
    using AttributeCollection = HashMap<String, AttributeDescriptor>;

    /// @brief Helper functions for working with attributes
    namespace AttributeHelpers
    {
        /// @brief Create a boolean attribute
        inline AttributeDescriptor makeBool(String key, bool value, String description = {})
        {
            return AttributeDescriptor(std::move(key), value, std::move(description));
        }

        /// @brief Create an integer attribute
        inline AttributeDescriptor makeInt(String key, int32 value, String description = {})
        {
            return AttributeDescriptor(std::move(key), value, std::move(description));
        }

        /// @brief Create a float attribute
        inline AttributeDescriptor makeFloat(String key, float value, String description = {})
        {
            return AttributeDescriptor(std::move(key), value, std::move(description));
        }

        /// @brief Create a string attribute
        inline AttributeDescriptor makeString(String key, String value, String description = {})
        {
            return AttributeDescriptor(std::move(key), std::move(value), std::move(description));
        }

        /// @brief Find an attribute by key in a collection
        inline AttributeDescriptor const* findAttribute(AttributeCollection const& attributes, String const& key)
        {
            auto iter = attributes.find(key);
            return (iter != attributes.end()) ? &iter->second : nullptr;
        }

        /// @brief Get an attribute value with default fallback
        template <typename T>
        T getAttributeValue(AttributeCollection const& attributes, String const& key, T const& defaultValue = T{})
        {
            if (auto const* attr = findAttribute(attributes, key))
            {
                return attr->getValue<T>();
            }

            return defaultValue;
        }
    }
}
