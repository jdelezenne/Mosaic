#pragma once

#include "Mosaic/Core/Types.hpp"

namespace Mosaic
{
    /// @brief Flags describing type characteristics
    enum class TypeTraits : uint32
    {
        None = 0,

        // Basic type categories
        Class = 1 << 0,
        Struct = 1 << 1,
        Enum = 1 << 2,
        Union = 1 << 3,
        Primitive = 1 << 4,

        // Type modifiers
        Abstract = 1 << 5,
        Final = 1 << 6,
        Template = 1 << 7,

        // Construction traits
        DefaultConstructible = 1 << 8,
        CopyConstructible = 1 << 9,
        MoveConstructible = 1 << 10,
        CopyAssignable = 1 << 11,
        MoveAssignable = 1 << 12,

        // Destruction traits
        TriviallyDestructible = 1 << 13,
        VirtualDestructor = 1 << 14,

        // Memory traits
        TriviallyCopyable = 1 << 15,
        StandardLayout = 1 << 16,
        Polymorphic = 1 << 17,

        // Serialization support
        Serializable = 1 << 18,

        // Reflection support
        Reflectable = 1 << 19,

        // Indirection / reference qualifiers
        Pointer = 1 << 20,
        LValueReference = 1 << 21,
        RValueReference = 1 << 22,

        Function = 1 << 23,
    };

    /// @brief Bitwise operations for TypeTraits
    constexpr TypeTraits operator|(TypeTraits lhs, TypeTraits rhs)
    {
        return static_cast<TypeTraits>(static_cast<uint32>(lhs) | static_cast<uint32>(rhs));
    }

    constexpr TypeTraits operator&(TypeTraits lhs, TypeTraits rhs)
    {
        return static_cast<TypeTraits>(static_cast<uint32>(lhs) & static_cast<uint32>(rhs));
    }

    constexpr TypeTraits operator^(TypeTraits lhs, TypeTraits rhs)
    {
        return static_cast<TypeTraits>(static_cast<uint32>(lhs) ^ static_cast<uint32>(rhs));
    }

    constexpr TypeTraits operator~(TypeTraits rhs)
    {
        return static_cast<TypeTraits>(~static_cast<uint32>(rhs));
    }

    constexpr TypeTraits& operator|=(TypeTraits& lhs, TypeTraits rhs)
    {
        lhs = lhs | rhs;
        return lhs;
    }

    constexpr TypeTraits& operator&=(TypeTraits& lhs, TypeTraits rhs)
    {
        lhs = lhs & rhs;
        return lhs;
    }

    constexpr TypeTraits& operator^=(TypeTraits& lhs, TypeTraits rhs)
    {
        lhs = lhs ^ rhs;
        return lhs;
    }

    /// @brief Check if type traits contains specific flags
    constexpr bool hasTraits(TypeTraits traits, TypeTraits flags)
    {
        return (traits & flags) == flags;
    }
}
