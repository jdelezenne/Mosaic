#pragma once

#include "Mosaic/Core/Deque.hpp"
#include "Mosaic/Core/Function.hpp"
#include "Mosaic/Core/HashMap.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Core/TypeInfo/AttributeDescriptor.hpp"
#include "Mosaic/Core/TypeInfo/FieldDescriptor.hpp"
#include "Mosaic/Core/TypeInfo/PropertyDescriptor.hpp"
#include "Mosaic/Core/TypeInfo/TypeId.hpp"
#include "Mosaic/Core/TypeInfo/TypeTraits.hpp"
#include "Mosaic/Core/Types.hpp"
#include "Mosaic/Core/Foundation.hpp"

#include <atomic>

namespace Mosaic
{
    /// @brief Function type for creating instances
    using ConstructorFunction = std::function<void*(void)>;

    /// @brief Function type for destroying instances
    using DestructorFunction = std::function<void(void*)>;

    /// @brief Function type for copying instances
    using CopyFunction = std::function<void*(void const*)>;

    /// @brief Function type for getting the size of a container instance
    using VectorSizeFunction = std::function<usize(void const*)>;

    /// @brief Function type for accessing a const element pointer from a container instance
    using VectorElementConstAccessorFunction = std::function<void const*(void const*, usize)>;

    /// @brief Function type for accessing a mutable element pointer from a container instance
    using VectorElementAccessorFunction = std::function<void*(void*, usize)>;

    /// @brief Function type for converting instances to string representation
    using ToStringFunction = std::function<String(void const*)>;

    /// @brief Descriptor for enum values
    struct EnumValueDescriptor final
    {
        String name;
        int64 value;
        AttributeCollection attributes;

        EnumValueDescriptor(String name, int64 value)
            : name(std::move(name))
            , value(value)
        {
        }
    };

    /// @brief Complete descriptor for a registered type
    class TypeDescriptor final
    {
    public:
        TypeId typeId;
        String name;
        String qualifiedName;
        usize size;
        usize alignment;
        TypeTraits traits;
        AttributeCollection attributes;

        // Base type information
        TypeId baseTypeId;

        // Instance management
        ConstructorFunction constructor;
        DestructorFunction destructor;
        CopyFunction copyConstructor;

        // Members
        Vector<FieldDescriptor> fields;
        Vector<PropertyDescriptor> properties;
        HashMap<String, FieldDescriptor*> fieldsByName;
        HashMap<String, PropertyDescriptor*> propertiesByName;

        // Enum-specific data
        Deque<EnumValueDescriptor> enumValues;
        HashMap<String, EnumValueDescriptor const*> enumValuesByName;
        HashMap<int64, EnumValueDescriptor const*> enumValuesByValue;

        // Vector container-specific data
        TypeId vectorElementTypeId;
        VectorSizeFunction vectorGetSize;
        VectorElementConstAccessorFunction vectorGetElementConst;
        VectorElementAccessorFunction vectorGetElement;

        // String conversion
        ToStringFunction toStringConverter;

        // Reference counting for cross-DLL safety
        mutable std::atomic<uint32> referenceCount{1};

        TypeDescriptor(TypeId typeId, String name, String qualifiedName, usize size, usize alignment, TypeTraits traits)
            : typeId(typeId)
            , name(std::move(name))
            , qualifiedName(std::move(qualifiedName))
            , size(size)
            , alignment(alignment)
            , traits(traits)
            , baseTypeId(TypeId::Invalid)
            , constructor(nullptr)
            , destructor(nullptr)
            , copyConstructor(nullptr)
            , vectorElementTypeId(TypeId::Invalid)
            , vectorGetSize(nullptr)
            , vectorGetElementConst(nullptr)
            , vectorGetElement(nullptr)
            , toStringConverter(nullptr)
        {
        }

        ~TypeDescriptor() = default;

        /// @brief Add reference (thread-safe)
        void addRef() const
        {
            referenceCount.fetch_add(1, std::memory_order_relaxed);
        }

        /// @brief Release reference (thread-safe)
        void release() const
        {
            if (referenceCount.fetch_sub(1, std::memory_order_acq_rel) == 1)
            {
                delete this;
            }
        }

        /// @brief Get current reference count
        uint32 getRefCount() const
        {
            return referenceCount.load(std::memory_order_acquire);
        }

        /// @brief Add a field to this type
        void addField(FieldDescriptor field)
        {
            String const& fieldName = field.name;
            fields.appendMake(std::move(field));
            fieldsByName[fieldName] = &fields.back();
        }

        /// @brief Add a property to this type
        void addProperty(PropertyDescriptor property)
        {
            String const& propertyName = property.name;
            properties.appendMake(std::move(property));
            propertiesByName[propertyName] = &properties.back();
        }

        /// @brief Add an enum value
        void addEnumValue(EnumValueDescriptor enumValue)
        {
            int64 const value = enumValue.value;

            enumValues.emplaceBack(std::move(enumValue));
            EnumValueDescriptor const* ptr = &enumValues.back();

            enumValuesByName[ptr->name] = ptr;
            enumValuesByValue[value] = ptr;
        }

        /// @brief Find field by name
        FieldDescriptor* findField(String const& name) const
        {
            auto it = fieldsByName.find(name);
            return (it != fieldsByName.end()) ? it->second : nullptr;
        }

        /// @brief Find property by name
        PropertyDescriptor* findProperty(String const& name) const
        {
            auto it = propertiesByName.find(name);
            return (it != propertiesByName.end()) ? it->second : nullptr;
        }

        /// @brief Find enum value by name
        EnumValueDescriptor const* findEnumValue(String const& name) const
        {
            auto it = enumValuesByName.find(name);
            return (it != enumValuesByName.end()) ? it->second : nullptr;
        }

        /// @brief Find enum value by numeric value
        EnumValueDescriptor const* findEnumValue(int64 value) const
        {
            auto it = enumValuesByValue.find(value);
            return (it != enumValuesByValue.end()) ? it->second : nullptr;
        }

        /// @brief Create a new instance (if constructor is available)
        void* createInstance() const
        {
            return constructor ? constructor() : nullptr;
        }

        /// @brief Destroy an instance (if destructor is available)
        void destroyInstance(void* instance) const
        {
            if (destructor && instance)
            {
                destructor(instance);
            }
        }

        /// @brief Copy an instance (if copy constructor is available)
        void* copyInstance(void const* instance) const
        {
            return (copyConstructor && instance) ? copyConstructor(instance) : nullptr;
        }

        /// @brief Check if type has specific traits
        bool hasTraits(TypeTraits requiredTraits) const
        {
            return Mosaic::hasTraits(traits, requiredTraits);
        }

        /// @brief Check if this type is derived from another type
        bool isDerivedFrom(TypeId baseType) const
        {
            // Simple check for now - could be extended for multiple inheritance
            return baseTypeId == baseType;
        }

        /// @brief Check if type is a class/struct
        bool isClass() const
        {
            return hasTraits(TypeTraits::Class) || hasTraits(TypeTraits::Struct);
        }

        /// @brief Check if type is an enum
        bool isEnum() const
        {
            return hasTraits(TypeTraits::Enum);
        }

        /// @brief Check if type is a pointer
        bool isPointer() const
        {
            return hasTraits(TypeTraits::Pointer);
        }

        /// @brief Check if type is an lvalue reference
        bool isLValueReference() const
        {
            return hasTraits(TypeTraits::LValueReference);
        }

        /// @brief Check if type is an rvalue reference
        bool isRValueReference() const
        {
            return hasTraits(TypeTraits::RValueReference);
        }

        /// @brief Check if type is a callable wrapper (e.g., std::function)
        bool isFunction() const
        {
            return hasTraits(TypeTraits::Function);
        }

        /// @brief Get all fields (including inherited)
        Vector<FieldDescriptor> const& getAllFields() const
        {
            return fields;
        }

        /// @brief Get all properties (including inherited)
        Vector<PropertyDescriptor> const& getAllProperties() const
        {
            return properties;
        }

        /// @brief Check if this type describes a Vector-like container
        bool isVector() const
        {
            return vectorElementTypeId.isValid();
        }

        /// @brief Check if this type is an Optional type
        bool isOptional() const
        {
            return vectorElementTypeId.isValid() &&
                   (qualifiedName.contains("Optional<") || name.contains("Optional<"));
        }

        /// @brief Check if this type is a HashMap or SortedMap
        bool isMap() const
        {
            return qualifiedName.contains("HashMap<") || qualifiedName.contains("SortedMap<") ||
                   name.contains("HashMap<") || name.contains("SortedMap<");
        }

        /// @brief Check if this type is a HashSet or SortedSet
        bool isSet() const
        {
            return qualifiedName.contains("HashSet<") || qualifiedName.contains("SortedSet<") ||
                   name.contains("HashSet<") || name.contains("SortedSet<");
        }

        /// @brief Get the number of elements in a vector instance
        usize getVectorSize(void const* instance) const
        {
            return vectorGetSize ? vectorGetSize(instance) : 0;
        }

        /// @brief Get a const pointer to an element in a vector instance
        void const* getVectorElementPointer(void const* instance, usize index) const
        {
            return vectorGetElementConst ? vectorGetElementConst(instance, index) : nullptr;
        }

        /// @brief Get a mutable pointer to an element in a vector instance
        void* getVectorElementPointer(void* instance, usize index) const
        {
            return vectorGetElement ? vectorGetElement(instance, index) : nullptr;
        }
    };
}
