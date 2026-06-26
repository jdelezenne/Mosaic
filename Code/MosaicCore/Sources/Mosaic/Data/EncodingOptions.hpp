#pragma once

#include "Mosaic/Core/HashMap.hpp"
#include "Mosaic/Core/MathUtilities.hpp"
#include "Mosaic/Core/Optional.hpp"
#include "Mosaic/Core/Result.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Core/TypeInfo/AttributeDescriptor.hpp"

namespace Mosaic::Data
{
    enum class EncodingOptionType
    {
        Bool,
        Integer,
        Float,
        String,
    };

    using EncodingOptionValue = std::variant<bool, int64, double, String>;

    struct EncodingOptionDefinition final
    {
        String key;
        String description;
        EncodingOptionType type;
        EncodingOptionValue defaultValue;
    };

    class EncodingOptionRegistry final
    {
    private:
        struct CaseInsensitiveHash
        {
            size_t operator()(String const& s) const
            {
                String lower = StringUtilities::toLower(s);
                return std::hash<String>{}(lower);
            }
        };

        struct CaseInsensitiveEqual
        {
            bool operator()(String const& a, String const& b) const
            {
                return StringUtilities::compareIgnoreCase(a, b) == 0;
            }
        };

        HashMap<String, EncodingOptionDefinition, CaseInsensitiveHash, CaseInsensitiveEqual> definitions;

        Optional<String> findCanonicalKey(String const& key) const;
        Result<EncodingOptionValue, String> coerceStringToValue(String const& key, String const& value, Optional<EncodingOptionType> defType) const;

    public:
        EncodingOptionRegistry() = default;

        void registerOption(EncodingOptionDefinition const& def)
        {
            if (def.key.isEmpty())
            {
                return;
            }
            definitions[def.key] = def;
        }

        bool isDefined(String const& key) const
        {
            return definitions.find(key) != definitions.end();
        }

        Optional<EncodingOptionDefinition> getDefinition(String const& key) const
        {
            auto iter = definitions.find(key);
            if (iter != definitions.end())
            {
                return iter->second;
            }
            return Optional<EncodingOptionDefinition>();
        }

        Result<HashMap<String, EncodingOptionValue>, String> parseOptionsJson(String const& jsonText) const;

        Result<bool, String> applyKeyValue(String const& key, String const& value, HashMap<String, EncodingOptionValue>& optionMap) const;
    };

    template <typename T>
    inline T getEncodingOption(HashMap<String, EncodingOptionValue> const& options, String const& key, T const& defaultValue = {})
    {
        auto iter = options.find(key);
        if (iter == options.end())
        {
            return defaultValue;
        }
        EncodingOptionValue const& v = iter->second;

        if constexpr (std::is_same_v<T, bool>)
        {
            auto p = std::get_if<bool>(&v);
            if (p != nullptr)
            {
                return *p;
            }
            return defaultValue;
        }
        else if constexpr (std::is_same_v<T, int64>)
        {
            auto intPtr = std::get_if<int64>(&v);
            if (intPtr != nullptr)
            {
                return *intPtr;
            }

            auto floatPtr = std::get_if<double>(&v);
            if (floatPtr != nullptr)
            {
                return static_cast<int64>(*floatPtr);
            }
            return defaultValue;
        }
        else if constexpr (std::is_same_v<T, int>)
        {
            auto ptr = std::get_if<int64>(&v);
            if (ptr != nullptr)
            {
                return static_cast<int>(*ptr);
            }

            auto pd = std::get_if<double>(&v);
            if (pd != nullptr)
            {
                return static_cast<int>(*pd);
            }
            return defaultValue;
        }
        else if constexpr (std::is_same_v<T, double>)
        {
            auto floatPtr = std::get_if<double>(&v);
            if (floatPtr != nullptr)
            {
                return *floatPtr;
            }

            auto intPtr = std::get_if<int64>(&v);
            if (intPtr != nullptr)
            {
                return static_cast<double>(*intPtr);
            }
            return defaultValue;
        }
        else if constexpr (std::is_same_v<T, String>)
        {
            auto ptr = std::get_if<String>(&v);
            if (ptr != nullptr)
            {
                return *ptr;
            }
            return defaultValue;
        }
        else
        {
            return defaultValue;
        }
    }
}
