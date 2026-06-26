#pragma once

#include "Mosaic/Core/Optional.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/TypeInfo/TypeDescriptor.hpp"
#include "Mosaic/Core/Vector.hpp"

namespace Mosaic
{
    struct PropertyPathSegment final
    {
        enum class Kind
        {
            Field,
            Property,
            Attribute,
        };

        Kind kind = Kind::Field;
        String name;
        Optional<usize> index;  // for vector indexing: segment[index]
    };

    struct PropertyPath final
    {
        String rootTypeName;  // empty for instance-relative paths
        Vector<PropertyPathSegment> segments;
    };

    PropertyPath parsePropertyPath(String const& input);

    struct TypePathResult final
    {
        TypeDescriptor const* type = nullptr;
        FieldDescriptor const* field = nullptr;
        PropertyDescriptor const* property = nullptr;
        String attributeName;
        bool hasAttribute = false;
        String attributeValue;
    };

    // Resolve a type-level path (root type required in path.rootTypeName)
    bool resolveTypePath(PropertyPath const& path, TypePathResult& out);

    struct InstancePathResult final
    {
        TypeDescriptor const* valueType = nullptr;
        void const* valuePtr = nullptr;  // may point into the instance; properties may be transient
    };

    // Resolve an instance path (relative to the given type & instance pointer)
    bool resolveInstancePath(
        TypeDescriptor const* rootType,
        void const* rootInstance,
        PropertyPath const& path,
        InstancePathResult& out);
}
