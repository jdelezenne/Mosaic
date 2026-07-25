#pragma once

#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Core/Types.hpp"

namespace Mosaic
{
    struct TypeId final
    {
        uint64 value;

        constexpr TypeId()
            : value(0)
        {
        }

        constexpr TypeId(uint64 id)
            : value(id)
        {
        }

        /// @brief Invalid value
        static const TypeId Invalid;

        /// @brief Create TypeId from string representation
        static TypeId fromString(String const& str)
        {
            if (str.isEmpty())
            {
                return Invalid;
            }

            auto parsed = StringUtilities::tryParseUInt64(str);
            if (!parsed.hasValue())
            {
                return Invalid;
            }

            return TypeId{parsed.getValue()};
        }

        /// @brief Check if this TypeId is valid (not equal to Invalid)
        constexpr bool isValid() const
        {
            return value != 0;
        }

        constexpr bool operator==(TypeId const& other) const
        {
            return value == other.value;
        }
        constexpr bool operator!=(TypeId const& other) const
        {
            return value != other.value;
        }
        constexpr bool operator<(TypeId const& other) const
        {
            return value < other.value;
        }

        constexpr operator uint64_t() const
        {
            return value;
        }
    };

    /// @brief Definition of TypeId::Invalid
    inline const TypeId TypeId::Invalid{0};

    /// @brief Compile-time string hashing for type IDs (null-terminated string)
    constexpr TypeId fnv1a_hash(char const* str, uint64_t hash = 14695981039346656037ULL)
    {
        return TypeId((*str == 0) ? hash : fnv1a_hash(str + 1, (hash ^ static_cast<unsigned char>(*str)) * 1099511628211ULL).value);
    }

    /// @brief Compile-time string hashing for type IDs (length-aware)
    constexpr TypeId fnv1a_hash(StringView sv, uint64_t hash = 14695981039346656037ULL)
    {
        return sv.isEmpty()
                 ? TypeId(hash)
                 : fnv1a_hash(sv.substring(1), (hash ^ static_cast<unsigned char>(sv.front())) * 1099511628211ULL);
    }
}

// Hash specialization for TypeId to work with HashMap
namespace std
{
    template <>
    struct hash<Mosaic::TypeId>
    {
        size_t operator()(Mosaic::TypeId const& id) const noexcept
        {
            return std::hash<uint64_t>{}(id.value);
        }
    };
}
