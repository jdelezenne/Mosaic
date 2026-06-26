#pragma once

/// @brief Mosaic Runtime Type Information System
///
/// This header provides a complete runtime type information system for Mosaic Core.
/// It enables reflection, serialization, and introspection of types at runtime while
/// maintaining type safety and cross-DLL compatibility.
///
/// Features:
/// - Compile-time type registration with static initialization
/// - Full type metadata (fields, properties, attributes)
/// - Cross-DLL safe reference counting
/// - Namespace support with fully qualified names
/// - Minimal manual input required
///
/// Usage:
/// ```cpp
/// class MyClass final
/// {
/// public:
///     int getValue() const { return value; }
///     void setValue(int v) { value = v; }
///
///     float publicField = 0.0f;
///
/// private:
///     int value = 42;
/// };
///
/// // Register the type
/// MOSAIC_TYPE(MyClass)
///
/// // Register fields and properties
/// MOSAIC_FIELD(MyClass, publicField)
/// MOSAIC_PROPERTY(MyClass, getValue, setValue)
///
/// // Add metadata
/// MOSAIC_DISPLAY_NAME(MyClass, "My Class")
/// MOSAIC_FIELD_DISPLAY_NAME(MyClass, publicField, "Public Field")
/// ```

// Core type system
#include "Mosaic/Core/TypeInfo/TypeId.hpp"
#include "Mosaic/Core/TypeInfo/TypeName.hpp"
#include "Mosaic/Core/TypeInfo/TypeTraits.hpp"

// Descriptors
#include "Mosaic/Core/TypeInfo/AttributeDescriptor.hpp"
#include "Mosaic/Core/TypeInfo/FieldDescriptor.hpp"
#include "Mosaic/Core/TypeInfo/PropertyDescriptor.hpp"
#include "Mosaic/Core/TypeInfo/TypeDescriptor.hpp"

// Registry and registration
#include "Mosaic/Core/TypeInfo/TypeRegistration.hpp"
#include "Mosaic/Core/TypeInfo/TypeRegistry.hpp"

// Macros
#include "Mosaic/Core/TypeInfo/AttributeMacros.hpp"
#include "Mosaic/Core/TypeInfo/TypeMacros.hpp"

namespace Mosaic
{
    /// @brief Utility functions for working with the type system
    namespace TypeSystemUtilities
    {
        /// @brief Get type descriptor for a type (compile-time)
        template <typename T>
        TypeDescriptor const* getTypeDescriptor()
        {
            return TypeRegistry::get().findType(getTypeId<T>());
        }

        /// @brief Get type descriptor by name (runtime)
        inline TypeDescriptor const* getTypeDescriptor(String const& qualifiedName)
        {
            return TypeRegistry::get().findType(qualifiedName);
        }

        /// @brief Get type descriptor by ID (runtime)
        inline TypeDescriptor const* getTypeDescriptor(TypeId typeId)
        {
            return TypeRegistry::get().findType(typeId);
        }

        /// @brief Check if a type is registered
        template <typename T>
        bool isTypeRegistered()
        {
            return TypeRegistry::get().isTypeRegistered(getTypeId<T>());
        }

        /// @brief Create an instance of a type if possible
        template <typename T>
        std::unique_ptr<T> createInstance()
        {
            if (auto descriptor = getTypeDescriptor<T>())
            {
                if (void* instance = descriptor->createInstance())
                {
                    return std::unique_ptr<T>(static_cast<T*>(instance));
                }
            }

            return nullptr;
        }

        /// @brief Get all types with specific traits
        inline Vector<TypeDescriptor const*> getTypesWithTraits(TypeTraits traits)
        {
            return TypeRegistry::get().getTypesWithTraits(traits);
        }

        /// @brief Get all registered types
        inline Vector<TypeDescriptor const*> getAllTypes()
        {
            return TypeRegistry::get().getAllTypes();
        }

        /// @brief Get registry statistics
        inline TypeRegistry::Statistics getRegistryStatistics()
        {
            return TypeRegistry::get().getStatistics();
        }
    }
}

/// @brief Convenience namespace alias
namespace MosaicTypeInfo = Mosaic::TypeSystemUtilities;
