#pragma once

#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/TypeInfo/TypeDescriptor.hpp"
#include "Mosaic/Core/TypeInfo/TypeRegistry.hpp"

#include <mutex>
#include <type_traits>

namespace Mosaic
{
    namespace Internal
    {
        /// @brief Helper to get or create type descriptor
        template <typename T>
        TypeDescriptor* getOrCreateTypeDescriptor()
        {
            static TypeDescriptor* descriptor = nullptr;
            static std::once_flag flag;

            std::call_once(
                flag, []()
                {
                    descriptor = createTypeDescriptor<T>();
                });

            return descriptor;
        }

        /// @brief Helper for static type registration
        template <typename T>
        class TypeRegistrar
        {
        public:
            TypeRegistrar()
            {
                TypeDescriptor* descriptor = getOrCreateTypeDescriptor<T>();
                registration = std::make_unique<AutoTypeRegistration>(descriptor);
            }

        private:
            std::unique_ptr<AutoTypeRegistration> registration;
        };
    }

    /// @brief Default implementation of getTypeTraits (will be specialized by MOSAIC_TYPE macro)
    template <typename T>
    constexpr TypeTraits getTypeTraits()
    {
        TypeTraits traits = TypeTraits::None;

        if constexpr (std::is_class_v<T>)
        {
            traits |= TypeTraits::Class;
        }
        else if constexpr (std::is_enum_v<T>)
        {
            traits |= TypeTraits::Enum;
        }
        else if constexpr (std::is_union_v<T>)
        {
            traits |= TypeTraits::Union;
        }
        else if constexpr (std::is_fundamental_v<T>)
        {
            traits |= TypeTraits::Primitive;
        }
        else
        {
            traits |= TypeTraits::Struct;
        }

        if constexpr (std::is_abstract_v<T>)
        {
            traits |= TypeTraits::Abstract;
        }

        if constexpr (std::is_final_v<T>)
        {
            traits |= TypeTraits::Final;
        }

        if constexpr (std::is_default_constructible_v<T>)
        {
            traits |= TypeTraits::DefaultConstructible;
        }

        if constexpr (std::is_copy_constructible_v<T>)
        {
            traits |= TypeTraits::CopyConstructible;
        }

        if constexpr (std::is_move_constructible_v<T>)
        {
            traits |= TypeTraits::MoveConstructible;
        }

        if constexpr (std::is_copy_assignable_v<T>)
        {
            traits |= TypeTraits::CopyAssignable;
        }

        if constexpr (std::is_move_assignable_v<T>)
        {
            traits |= TypeTraits::MoveAssignable;
        }

        if constexpr (std::is_trivially_destructible_v<T>)
        {
            traits |= TypeTraits::TriviallyDestructible;
        }

        if constexpr (std::has_virtual_destructor_v<T>)
        {
            traits |= TypeTraits::VirtualDestructor;
        }

        if constexpr (std::is_trivially_copyable_v<T>)
        {
            traits |= TypeTraits::TriviallyCopyable;
        }

        if constexpr (std::is_standard_layout_v<T>)
        {
            traits |= TypeTraits::StandardLayout;
        }

        if constexpr (std::is_polymorphic_v<T>)
        {
            traits |= TypeTraits::Polymorphic;
        }

        if constexpr (std::is_pointer_v<T>)
        {
            traits |= TypeTraits::Pointer;
        }

        if constexpr (std::is_lvalue_reference_v<T>)
        {
            traits |= TypeTraits::LValueReference;
        }

        if constexpr (std::is_rvalue_reference_v<T>)
        {
            traits |= TypeTraits::RValueReference;
        }

        // Detect std::function<...> generically via name inspection
        {
            constexpr auto name = getQualifiedTypeName<T>();
            if (name.findFirst("function<") != StringView::InvalidIndex)
            {
                traits |= TypeTraits::Function;
            }
        }

        return traits;
    }
}