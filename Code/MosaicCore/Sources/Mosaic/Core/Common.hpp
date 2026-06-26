#pragma once

#include <type_traits>

/// @brief Common utility macros for the Mosaic codebase

// DLL Export/Import macro for cross-platform compatibility
#ifdef _WIN32
#ifdef MosaicCore_EXPORTS
#define MOSAIC_API __declspec(dllexport)
#else
#define MOSAIC_API __declspec(dllimport)
#endif
#elif defined(__APPLE__)
#ifdef MosaicCore_EXPORTS
#define MOSAIC_API __attribute__((visibility("default")))
#else
#define MOSAIC_API
#endif
#else
#define MOSAIC_API
#endif

/// @brief Helper macro for concatenation
#define MOSAIC_CONCAT(a, b) MOSAIC_CONCAT_IMPL(a, b)
#define MOSAIC_CONCAT_IMPL(a, b) a##b

/// @brief Macro to make a class non-copyable
#define MOSAIC_NON_COPYABLE(ClassName)    \
    ClassName(const ClassName&) = delete; \
    ClassName& operator=(const ClassName&) = delete;

/// @brief Macro to make a class non-movable
#define MOSAIC_NON_MOVABLE(ClassName) \
    ClassName(ClassName&&) = delete;  \
    ClassName& operator=(ClassName&&) = delete;

/// @brief Macro to make a class both non-copyable and non-movable
#define MOSAIC_NON_COPYABLE_NON_MOVABLE(ClassName) \
    MOSAIC_NON_COPYABLE(ClassName)                 \
    MOSAIC_NON_MOVABLE(ClassName)

/// @brief Macro for interface classes with virtual destructor
#define MOSAIC_INTERFACE(ClassName) \
    virtual ~ClassName() = default

/// @brief Macro for static utility classes that should never be instantiated
#define MOSAIC_STATIC_CLASS(ClassName) \
private:                               \
    ClassName() = delete;              \
    MOSAIC_NON_COPYABLE_NON_MOVABLE(ClassName)

/// @brief Macro for enum class bitwise operators (common pattern for flags)
#define MOSAIC_ENUM_CLASS_OPERATORS(EnumType)                                    \
    inline constexpr EnumType operator|(EnumType a, EnumType b)                  \
    {                                                                            \
        return static_cast<EnumType>(static_cast<int>(a) | static_cast<int>(b)); \
    }                                                                            \
    inline constexpr EnumType operator&(EnumType a, EnumType b)                  \
    {                                                                            \
        return static_cast<EnumType>(static_cast<int>(a) & static_cast<int>(b)); \
    }                                                                            \
    inline constexpr EnumType operator^(EnumType a, EnumType b)                  \
    {                                                                            \
        return static_cast<EnumType>(static_cast<int>(a) ^ static_cast<int>(b)); \
    }                                                                            \
    inline constexpr EnumType operator~(EnumType a)                              \
    {                                                                            \
        return static_cast<EnumType>(~static_cast<int>(a));                      \
    }                                                                            \
    inline EnumType& operator|=(EnumType& a, EnumType b)                         \
    {                                                                            \
        return a = a | b;                                                        \
    }                                                                            \
    inline EnumType& operator&=(EnumType& a, EnumType b)                         \
    {                                                                            \
        return a = a & b;                                                        \
    }                                                                            \
    inline EnumType& operator^=(EnumType& a, EnumType b)                         \
    {                                                                            \
        return a = a ^ b;                                                        \
    }

/// @brief Macro to default all special member functions (ctor/dtor/copy/move)
#define MOSAIC_DEFAULT_COPYABLE_MOVABLE(ClassName)    \
public:                                               \
    ClassName() = default;                            \
    ClassName(ClassName const&) = default;            \
    ClassName(ClassName&&) = default;                 \
    ClassName& operator=(ClassName const&) = default; \
    ClassName& operator=(ClassName&&) = default;      \
    ~ClassName() = default

/// @brief Macro variant for types requiring constexpr constructors (e.g., views)
#define MOSAIC_DEFAULT_COPYABLE_MOVABLE_CONSTEXPR(ClassName) \
public:                                                      \
    constexpr ClassName() = default;                         \
    constexpr ClassName(ClassName const&) = default;         \
    constexpr ClassName(ClassName&&) = default;              \
    ClassName& operator=(ClassName const&) = default;        \
    ClassName& operator=(ClassName&&) = default;             \
    ~ClassName() = default

/// @brief Macro for copyable/movable types without default constructor
#define MOSAIC_COPYABLE_MOVABLE_NO_DEFAULT_CTOR(ClassName) \
public:                                                    \
    ClassName() = delete;                                  \
    ClassName(ClassName const&) = default;                 \
    ClassName(ClassName&&) = default;                      \
    ClassName& operator=(ClassName const&) = default;      \
    ClassName& operator=(ClassName&&) = default;           \
    ~ClassName() = default

namespace Mosaic
{
    /// @brief Generic template for strongly-typed enums that support bitwise operations
    /// This provides a reusable and type-safe way to add bitwise operators to any enum
    template <typename Enum>
    struct BitwiseEnum
    {
        using UnderlyingType = std::underlying_type_t<Enum>;

        static constexpr Enum fromUnderlying(UnderlyingType value)
        {
            return static_cast<Enum>(value);
        }

        static constexpr UnderlyingType toUnderlying(Enum value)
        {
            return static_cast<UnderlyingType>(value);
        }
    };

    /// @brief Bitwise OR operator for enums
    template <typename Enum>
    constexpr Enum operator|(Enum lhs, Enum rhs)
    {
        return BitwiseEnum<Enum>::fromUnderlying(
            BitwiseEnum<Enum>::toUnderlying(lhs) |
            BitwiseEnum<Enum>::toUnderlying(rhs));
    }

    /// @brief Bitwise AND operator for enums
    template <typename Enum>
    constexpr Enum operator&(Enum lhs, Enum rhs)
    {
        return BitwiseEnum<Enum>::fromUnderlying(
            BitwiseEnum<Enum>::toUnderlying(lhs) &
            BitwiseEnum<Enum>::toUnderlying(rhs));
    }

    /// @brief Bitwise XOR operator for enums
    template <typename Enum>
    constexpr Enum operator^(Enum lhs, Enum rhs)
    {
        return BitwiseEnum<Enum>::fromUnderlying(
            BitwiseEnum<Enum>::toUnderlying(lhs) ^
            BitwiseEnum<Enum>::toUnderlying(rhs));
    }

    /// @brief Bitwise NOT operator for enums
    template <typename Enum>
    constexpr Enum operator~(Enum lhs)
    {
        return BitwiseEnum<Enum>::fromUnderlying(
            ~BitwiseEnum<Enum>::toUnderlying(lhs));
    }

    /// @brief Bitwise OR assignment operator for enums
    template <typename Enum>
    constexpr Enum& operator|=(Enum& lhs, Enum rhs)
    {
        lhs = lhs | rhs;
        return lhs;
    }

    /// @brief Bitwise AND assignment operator for enums
    template <typename Enum>
    constexpr Enum& operator&=(Enum& lhs, Enum rhs)
    {
        lhs = lhs & rhs;
        return lhs;
    }

    /// @brief Bitwise XOR assignment operator for enums
    template <typename Enum>
    constexpr Enum& operator^=(Enum& lhs, Enum rhs)
    {
        lhs = lhs ^ rhs;
        return lhs;
    }

    /// @brief Check if an enum value has a specific flag set
    template <typename Enum>
    constexpr bool hasFlag(Enum value, Enum flag)
    {
        return (value & flag) != BitwiseEnum<Enum>::fromUnderlying(0);
    }

    // Modifier mask (bitwise OR)
    namespace Mod
    {
        constexpr int Control = 1 << 0;
        constexpr int Shift = 1 << 1;
        constexpr int Alt = 1 << 2;
        constexpr int Super = 1 << 3;  // Command on macOS
    }
}
