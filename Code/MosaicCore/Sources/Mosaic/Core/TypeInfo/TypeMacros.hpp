#pragma once

#include "Mosaic/Core/Common.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/TypeInfo/AttributeDescriptor.hpp"
#include "Mosaic/Core/TypeInfo/FieldDescriptor.hpp"
#include "Mosaic/Core/Types.hpp"

#include <functional>
#include <type_traits>

/// @brief Main macro to add type information to a class/struct
#define MOSAIC_TYPE_INFO(ClassName)                                                                              \
public:                                                                                                          \
    using ThisType = ClassName;                                                                                  \
                                                                                                                 \
    static constexpr ::Mosaic::TypeId getStaticTypeId()                                                          \
    {                                                                                                            \
        return ::Mosaic::getTypeId<ThisType>();                                                                  \
    }                                                                                                            \
                                                                                                                 \
    static ::Mosaic::String getStaticTypeName()                                                                  \
    {                                                                                                            \
        return ::Mosaic::getQualifiedTypeNameString<ThisType>();                                                 \
    }                                                                                                            \
                                                                                                                 \
    static ::Mosaic::TypeDescriptor const* getStaticTypeDescriptor()                                             \
    {                                                                                                            \
        return ::Mosaic::TypeRegistry::get().findType(getStaticTypeId());                                        \
    }                                                                                                            \
                                                                                                                 \
    ::Mosaic::TypeId getTypeId() const                                                                           \
    {                                                                                                            \
        return getStaticTypeId();                                                                                \
    }                                                                                                            \
                                                                                                                 \
    ::Mosaic::TypeDescriptor const* getTypeDescriptor() const                                                    \
    {                                                                                                            \
        return getStaticTypeDescriptor();                                                                        \
    }                                                                                                            \
                                                                                                                 \
private:                                                                                                         \
    static inline ::Mosaic::Internal::TypeRegistrar<ThisType> MOSAIC_CONCAT(s_typeRegistrar_, __LINE__);         \
    static inline struct MOSAIC_CONCAT(DefinitionGuard_, __LINE__)                                               \
    {                                                                                                            \
        MOSAIC_CONCAT(DefinitionGuard_, __LINE__)()                                                              \
        {                                                                                                        \
            ::Mosaic::TypeRegistry::get().recordDefinition(::Mosaic::getTypeId<ThisType>(), __FILE__, __LINE__); \
        }                                                                                                        \
    } MOSAIC_CONCAT(s_definitionGuard_, __LINE__);

namespace Mosaic
{
    namespace Internal
    {
        template <typename T>
        struct isStdFunction : std::false_type
        {
        };
        template <typename R, typename... Args>
        struct isStdFunction<std::function<R(Args...)>> : std::true_type
        {
        };

        // Attach a Default attribute for safe, trivially representable field types
        template <typename OwnerT, typename FieldT>
        inline void attachDefaultValueAttribute(::Mosaic::FieldDescriptor& fieldDescriptor)
        {
            // Only when OwnerT can be value-initialized
            if constexpr (std::is_default_constructible_v<OwnerT>)
            {
                OwnerT owner{};  // value-initialize (zero + in-class initializers)
                auto const* basePtr = reinterpret_cast<unsigned char const*>(&owner);
                auto const* fieldPtr = reinterpret_cast<FieldT const*>(basePtr + fieldDescriptor.offset);
                if (!fieldPtr)
                {
                    return;
                }

                if constexpr (std::is_same_v<FieldT, bool>)
                {
                    fieldDescriptor.attributes.emplace("Default", ::Mosaic::AttributeDescriptor("Default", static_cast<bool>(*fieldPtr)));
                }
                else if constexpr (std::is_integral_v<FieldT> && !std::is_same_v<FieldT, bool>)
                {
                    fieldDescriptor.attributes.emplace("Default", ::Mosaic::AttributeDescriptor("Default", static_cast<::Mosaic::int64>(*fieldPtr)));
                }
                else if constexpr (std::is_enum_v<FieldT>)
                {
                    fieldDescriptor.attributes.emplace("Default", ::Mosaic::AttributeDescriptor("Default", static_cast<::Mosaic::int64>(*fieldPtr)));
                }
                else if constexpr (std::is_floating_point_v<FieldT>)
                {
                    fieldDescriptor.attributes.emplace("Default", ::Mosaic::AttributeDescriptor("Default", static_cast<double>(*fieldPtr)));
                }
                else if constexpr (std::is_same_v<FieldT, String> || std::is_same_v<FieldT, ::Mosaic::String>)
                {
                    fieldDescriptor.attributes.emplace("Default", ::Mosaic::AttributeDescriptor("Default", ::Mosaic::String(*fieldPtr)));
                }
                else
                {
                    // For other types we skip; callers can provide explicit attributes if desired
                }
            }
        }
    }

/// @brief Register an alias name for an existing type
#define MOSAIC_REGISTER_TYPE_ALIAS(Type, AliasLiteral)                                                                  \
    namespace                                                                                                          \
    {                                                                                                                  \
        static struct MOSAIC_CONCAT(TypeAliasRegistrar_, __LINE__)                                                     \
        {                                                                                                              \
            MOSAIC_CONCAT(TypeAliasRegistrar_, __LINE__)()                                                             \
            {                                                                                                          \
                ::Mosaic::TypeDescriptor* d = ::Mosaic::Internal::getOrCreateTypeDescriptor<Type>();                  \
                if (!d)                                                                                                \
                {                                                                                                      \
                    return;                                                                                            \
                }                                                                                                      \
                d->name = ::Mosaic::String(AliasLiteral);                                                              \
                d->qualifiedName = ::Mosaic::String(AliasLiteral);                                                     \
                static ::Mosaic::AutoTypeRegistration MOSAIC_CONCAT(s_autoTypeAliasReg_, __LINE__)(d);                 \
            }                                                                                                          \
        } MOSAIC_CONCAT(s_typeAliasRegistrar_, __LINE__);
}

/// @brief Macro for derived types that inherit from a base type
#define MOSAIC_DERIVED_TYPE_INFO(ClassName, BaseClassName)                                                       \
public:                                                                                                          \
    using ThisType = ClassName;                                                                                  \
    using BaseType = BaseClassName;                                                                              \
                                                                                                                 \
    static constexpr ::Mosaic::TypeId getStaticTypeId()                                                          \
    {                                                                                                            \
        return ::Mosaic::getTypeId<ThisType>();                                                                  \
    }                                                                                                            \
                                                                                                                 \
    static ::Mosaic::String getStaticTypeName()                                                                  \
    {                                                                                                            \
        return ::Mosaic::getQualifiedTypeNameString<ThisType>();                                                 \
    }                                                                                                            \
                                                                                                                 \
    static ::Mosaic::TypeDescriptor const* getStaticTypeDescriptor()                                             \
    {                                                                                                            \
        return ::Mosaic::TypeRegistry::get().findType(getStaticTypeId());                                        \
    }                                                                                                            \
                                                                                                                 \
    ::Mosaic::TypeId getTypeId() const                                                                           \
    {                                                                                                            \
        return getStaticTypeId();                                                                                \
    }                                                                                                            \
                                                                                                                 \
    ::Mosaic::TypeDescriptor const* getTypeDescriptor() const                                                    \
    {                                                                                                            \
        return getStaticTypeDescriptor();                                                                        \
    }                                                                                                            \
                                                                                                                 \
private:                                                                                                         \
    static inline ::Mosaic::Internal::TypeRegistrar<ThisType> MOSAIC_CONCAT(s_typeRegistrar_, __LINE__);         \
    static inline struct MOSAIC_CONCAT(BaseTypeLink_, __LINE__)                                                  \
    {                                                                                                            \
        MOSAIC_CONCAT(BaseTypeLink_, __LINE__)()                                                                 \
        {                                                                                                        \
            auto* d = ::Mosaic::Internal::getOrCreateTypeDescriptor<ThisType>();                                 \
            d->baseTypeId = ::Mosaic::getTypeId<BaseType>();                                                     \
        }                                                                                                        \
    } MOSAIC_CONCAT(s_baseTypeLink_, __LINE__);                                                                  \
    static inline struct MOSAIC_CONCAT(DefinitionGuard_, __LINE__)                                               \
    {                                                                                                            \
        MOSAIC_CONCAT(DefinitionGuard_, __LINE__)()                                                              \
        {                                                                                                        \
            ::Mosaic::TypeRegistry::get().recordDefinition(::Mosaic::getTypeId<ThisType>(), __FILE__, __LINE__); \
        }                                                                                                        \
    } MOSAIC_CONCAT(s_definitionGuard_, __LINE__);

/// @brief Template specialization macro - must be placed OUTSIDE the class at namespace scope
#define MOSAIC_REGISTER_TYPE_TRAITS(Type)                                                                                \
    namespace Mosaic                                                                                                     \
    {                                                                                                                    \
        template <>                                                                                                      \
        constexpr TypeTraits getTypeTraits<Type>()                                                                       \
        {                                                                                                                \
            using T = Type;                                                                                              \
            TypeTraits traits = ::Mosaic::TypeTraits::None;                                                              \
            if constexpr (std::is_class_v<T>)                                                                            \
                traits |= ::Mosaic::TypeTraits::Class;                                                                   \
            if constexpr (std::is_enum_v<T>)                                                                             \
                traits |= ::Mosaic::TypeTraits::Enum;                                                                    \
            if constexpr (std::is_union_v<T>)                                                                            \
                traits |= ::Mosaic::TypeTraits::Union;                                                                   \
            if constexpr (std::is_fundamental_v<T>)                                                                      \
                traits |= ::Mosaic::TypeTraits::Primitive;                                                               \
            if constexpr (!std::is_class_v<T> && !std::is_enum_v<T> && !std::is_union_v<T> && !std::is_fundamental_v<T>) \
                traits |= ::Mosaic::TypeTraits::Struct;                                                                  \
            if constexpr (std::is_abstract_v<T>)                                                                         \
                traits |= ::Mosaic::TypeTraits::Abstract;                                                                \
            if constexpr (std::is_final_v<T>)                                                                            \
                traits |= ::Mosaic::TypeTraits::Final;                                                                   \
            if constexpr (std::is_default_constructible_v<T>)                                                            \
                traits |= ::Mosaic::TypeTraits::DefaultConstructible;                                                    \
            if constexpr (std::is_copy_constructible_v<T>)                                                               \
                traits |= ::Mosaic::TypeTraits::CopyConstructible;                                                       \
            if constexpr (std::is_move_constructible_v<T>)                                                               \
                traits |= ::Mosaic::TypeTraits::MoveConstructible;                                                       \
            if constexpr (std::is_copy_assignable_v<T>)                                                                  \
                traits |= ::Mosaic::TypeTraits::CopyAssignable;                                                          \
            if constexpr (std::is_move_assignable_v<T>)                                                                  \
                traits |= ::Mosaic::TypeTraits::MoveAssignable;                                                          \
            if constexpr (std::is_trivially_destructible_v<T>)                                                           \
                traits |= ::Mosaic::TypeTraits::TriviallyDestructible;                                                   \
            if constexpr (std::has_virtual_destructor_v<T>)                                                              \
                traits |= ::Mosaic::TypeTraits::VirtualDestructor;                                                       \
            if constexpr (std::is_trivially_copyable_v<T>)                                                               \
                traits |= ::Mosaic::TypeTraits::TriviallyCopyable;                                                       \
            if constexpr (std::is_standard_layout_v<T>)                                                                  \
                traits |= ::Mosaic::TypeTraits::StandardLayout;                                                          \
            if constexpr (std::is_polymorphic_v<T>)                                                                      \
                traits |= ::Mosaic::TypeTraits::Polymorphic;                                                             \
            if constexpr (std::is_pointer_v<T>)                                                                          \
                traits |= ::Mosaic::TypeTraits::Pointer;                                                                 \
            if constexpr (std::is_lvalue_reference_v<T>)                                                                 \
                traits |= ::Mosaic::TypeTraits::LValueReference;                                                         \
            if constexpr (std::is_rvalue_reference_v<T>)                                                                 \
                traits |= ::Mosaic::TypeTraits::RValueReference;                                                         \
            return traits;                                                                                               \
        }                                                                                                                \
    }

/// @brief Register a field for reflection (new system - single parameter)
#define MOSAIC_FIELD(Field)                                                                                   \
private:                                                                                                      \
    static inline struct MOSAIC_CONCAT(FieldReg_, Field)                                                      \
    {                                                                                                         \
        MOSAIC_CONCAT(FieldReg_, Field)()                                                                     \
        {                                                                                                     \
            ::Mosaic::TypeDescriptor* descriptor = ::Mosaic::Internal::getOrCreateTypeDescriptor<ThisType>(); \
            static ::Mosaic::Internal::TypeRegistrar<decltype(ThisType::Field)>                               \
                MOSAIC_CONCAT(s_fieldTypeReg_, Field);                                                        \
            _Pragma("clang diagnostic push")                                                                  \
            _Pragma("clang diagnostic ignored \"-Winvalid-offsetof\"")                                        \
            size_t offset = offsetof(ThisType, Field);                                                        \
            _Pragma("clang diagnostic pop")                                                                   \
            auto fieldDescriptor = ::Mosaic::makeFieldDescriptor(                                             \
                ::Mosaic::String(#Field),                                                                     \
                ::Mosaic::getTypeId<decltype(ThisType::Field)>(),                                             \
                ::Mosaic::getTypeId<ThisType>(),                                                              \
                offset,                                                                                       \
                sizeof(decltype(ThisType::Field)));                                                           \
            descriptor->addField(std::move(fieldDescriptor));                                                 \
        }                                                                                                     \
    } MOSAIC_CONCAT(s_fieldReg_, Field);

/// @brief Register a read-only property
#define MOSAIC_PROPERTY_READONLY(GetterMethod)                                                                \
private:                                                                                                      \
    static inline struct MOSAIC_CONCAT(PropertyRO_, GetterMethod)                                             \
    {                                                                                                         \
        MOSAIC_CONCAT(PropertyRO_, GetterMethod)()                                                            \
        {                                                                                                     \
            ::Mosaic::TypeDescriptor* descriptor = ::Mosaic::Internal::getOrCreateTypeDescriptor<ThisType>(); \
            using ReturnType = decltype(std::declval<ThisType>().GetterMethod());                             \
            static ::Mosaic::Internal::TypeRegistrar<ReturnType> MOSAIC_CONCAT(s_propTypeReg_, GetterMethod); \
            auto propertyDescriptor = ::Mosaic::makePropertyDescriptor<ThisType, ReturnType>(                 \
                ::Mosaic::String(#GetterMethod),                                                              \
                ::Mosaic::getTypeId<ReturnType>(),                                                            \
                ::Mosaic::getTypeId<ThisType>(),                                                              \
                &ThisType::GetterMethod);                                                                     \
            descriptor->addProperty(std::move(propertyDescriptor));                                           \
        }                                                                                                     \
    } MOSAIC_CONCAT(s_propRO_, GetterMethod);

/// @brief Register a read-write property
#define MOSAIC_PROPERTY(GetterMethod, SetterMethod)                                                           \
private:                                                                                                      \
    static inline struct MOSAIC_CONCAT(PropertyRW_, GetterMethod)                                             \
    {                                                                                                         \
        MOSAIC_CONCAT(PropertyRW_, GetterMethod)()                                                            \
        {                                                                                                     \
            ::Mosaic::TypeDescriptor* descriptor = ::Mosaic::Internal::getOrCreateTypeDescriptor<ThisType>(); \
            using ReturnType = decltype(std::declval<ThisType>().GetterMethod());                             \
            static ::Mosaic::Internal::TypeRegistrar<ReturnType> MOSAIC_CONCAT(s_propTypeReg_, GetterMethod); \
            auto propertyDescriptor = ::Mosaic::makePropertyDescriptor<ThisType, ReturnType>(                 \
                ::Mosaic::String(#GetterMethod),                                                              \
                ::Mosaic::getTypeId<ReturnType>(),                                                            \
                ::Mosaic::getTypeId<ThisType>(),                                                              \
                &ThisType::GetterMethod,                                                                      \
                &ThisType::SetterMethod);                                                                     \
            descriptor->addProperty(std::move(propertyDescriptor));                                           \
        }                                                                                                     \
    } MOSAIC_CONCAT(s_propRW_, GetterMethod);

/// @brief Register an enum with type info
#define MOSAIC_ENUM_TYPE(EnumType)                                                                                   \
    namespace                                                                                                        \
    {                                                                                                                \
        static ::Mosaic::Internal::TypeRegistrar<EnumType> MOSAIC_CONCAT(s_enumRegistrar_, __LINE__);                \
        static struct MOSAIC_CONCAT(EnumDefGuard_, __LINE__)                                                         \
        {                                                                                                            \
            MOSAIC_CONCAT(EnumDefGuard_, __LINE__)()                                                                 \
            {                                                                                                        \
                ::Mosaic::TypeRegistry::get().recordDefinition(::Mosaic::getTypeId<EnumType>(), __FILE__, __LINE__); \
            }                                                                                                        \
        } MOSAIC_CONCAT(s_enumDefGuard_, __LINE__);                                                                  \
    }

#define MOSAIC_REGISTER_ENUM_TYPE(EnumType) \
    MOSAIC_REGISTER_TYPE_TRAITS(EnumType)

/// @brief Register an enum value - place outside enum
#define MOSAIC_ENUM_VALUE(EnumType, ValueName)                                                                    \
    namespace                                                                                                     \
    {                                                                                                             \
        static struct MOSAIC_CONCAT(EnumValueRegistrar_, __LINE__)                                                \
        {                                                                                                         \
            MOSAIC_CONCAT(EnumValueRegistrar_, __LINE__)()                                                        \
            {                                                                                                     \
                ::Mosaic::TypeDescriptor* descriptor = ::Mosaic::Internal::getOrCreateTypeDescriptor<EnumType>(); \
                descriptor->addEnumValue(::Mosaic::EnumValueDescriptor(                                           \
                    ::Mosaic::String(#ValueName),                                                                 \
                    static_cast<::Mosaic::int64>(EnumType::ValueName)));                                          \
            }                                                                                                     \
        } MOSAIC_CONCAT(s_enumReg_, __LINE__);                                                                    \
    }

/// @brief Type display name - place after type declaration
#define MOSAIC_TYPE_DISPLAY_NAME(DisplayName)                                                                         \
private:                                                                                                              \
    static inline struct MOSAIC_CONCAT(TypeDisplayName_, __LINE__)                                                    \
    {                                                                                                                 \
        MOSAIC_CONCAT(TypeDisplayName_, __LINE__)()                                                                   \
        {                                                                                                             \
            ::Mosaic::TypeDescriptor* descriptor = ::Mosaic::Internal::getOrCreateTypeDescriptor<ThisType>();         \
            descriptor->attributes.emplace("DisplayName", ::Mosaic::AttributeDescriptor("DisplayName", DisplayName)); \
        }                                                                                                             \
    } MOSAIC_CONCAT(s_typeDisplayName_, __LINE__);

/// @brief Type description - place after type declaration
#define MOSAIC_TYPE_DESCRIPTION(Description)                                                                          \
private:                                                                                                              \
    static inline struct MOSAIC_CONCAT(TypeDescription_, __LINE__)                                                    \
    {                                                                                                                 \
        MOSAIC_CONCAT(TypeDescription_, __LINE__)()                                                                   \
        {                                                                                                             \
            ::Mosaic::TypeDescriptor* descriptor = ::Mosaic::Internal::getOrCreateTypeDescriptor<ThisType>();         \
            descriptor->attributes.emplace("Description", ::Mosaic::AttributeDescriptor("Description", Description)); \
        }                                                                                                             \
    } MOSAIC_CONCAT(s_typeDescription_, __LINE__);

/// @brief Macro to ensure type registration is linked in this translation unit
#define MOSAIC_REGISTER_TYPE_INFO(ClassName)                \
    namespace                                               \
    {                                                       \
        static ::Mosaic::Internal::TypeRegistrar<ClassName> \
            MOSAIC_CONCAT(s_typeRegistrar_, ClassName);     \
    }

/// @brief Safely register any type (including primitives/std types) with alias-stable names
#define MOSAIC_REGISTER_TYPE_PRIMITIVE(Type)                                                                                 \
    namespace                                                                                                                \
    {                                                                                                                        \
        static struct MOSAIC_CONCAT(PrimitiveTypeRegistrar_, __LINE__)                                                       \
        {                                                                                                                    \
            MOSAIC_CONCAT(PrimitiveTypeRegistrar_, __LINE__)()                                                               \
            {                                                                                                                \
                ::Mosaic::TypeDescriptor* d = ::Mosaic::Internal::getOrCreateTypeDescriptor<Type>();                         \
                if (!d)                                                                                                      \
                {                                                                                                            \
                    return;                                                                                                  \
                }                                                                                                            \
                                                                                                                             \
                ::Mosaic::String aliasQualified = ::Mosaic::String(#Type);                                                   \
                ::Mosaic::String aliasSimple = aliasQualified;                                                               \
                {                                                                                                            \
                    size_t pos = aliasQualified.findLast("::");                                                            \
                    if (pos != ::Mosaic::String::noPosition)                                                                 \
                    {                                                                                                        \
                        aliasSimple = aliasQualified.substring(pos + 2);                                                     \
                    }                                                                                                        \
                }                                                                                                            \
                                                                                                                             \
                ::Mosaic::String originalQualified = ::Mosaic::getQualifiedTypeNameString<Type>();                           \
                                                                                                                             \
                d->name = aliasSimple;                                                                                       \
                d->qualifiedName = aliasQualified;                                                                           \
                                                                                                                             \
                static ::Mosaic::AutoTypeRegistration MOSAIC_CONCAT(s_autoTypeReg_, __LINE__)(d);                            \
                                                                                                                             \
                ::Mosaic::TypeRegistry::get().registerAlias(d->typeId, originalQualified);                                   \
            }                                                                                                                \
        } MOSAIC_CONCAT(s_primitiveTypeRegistrar_, __LINE__);                                                                \
    }

/// @brief Register a custom toString converter for a type
/// @param Type The type to register a converter for
/// @param ConverterLambda A lambda that takes a const reference to Type and returns a String
#define MOSAIC_REGISTER_TYPE_TOSTRING(Type, ConverterLambda)                                     \
    namespace                                                                                     \
    {                                                                                             \
        static struct MOSAIC_CONCAT(ToStringRegistrar_, __LINE__)                                 \
        {                                                                                         \
            MOSAIC_CONCAT(ToStringRegistrar_, __LINE__)()                                         \
            {                                                                                     \
                ::Mosaic::TypeDescriptor* descriptor = ::Mosaic::Internal::getOrCreateTypeDescriptor<Type>(); \
                if (descriptor)                                                                   \
                {                                                                                 \
                    descriptor->toStringConverter = [](void const* ptr) -> ::Mosaic::String       \
                    {                                                                             \
                        if (ptr == nullptr)                                                       \
                        {                                                                         \
                            return ::Mosaic::String();                                            \
                        }                                                                         \
                        auto const* typedPtr = static_cast<Type const*>(ptr);                     \
                        return ConverterLambda(*typedPtr);                                        \
                    };                                                                            \
                }                                                                                 \
            }                                                                                     \
        } MOSAIC_CONCAT(s_toStringReg_, __LINE__);                                                \
    }
