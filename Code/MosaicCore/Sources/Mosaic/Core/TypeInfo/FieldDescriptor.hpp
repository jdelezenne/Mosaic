#pragma once

#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Core/TypeInfo/AttributeDescriptor.hpp"
#include "Mosaic/Core/TypeInfo/TypeId.hpp"

namespace Mosaic
{
    /// @brief Data-only field descriptor with offset-based access
    struct FieldDescriptor final
    {
        String name;
        TypeId fieldTypeId;
        TypeId ownerTypeId;
        size_t offset;
        size_t size;
        AttributeCollection attributes;
        bool canReadFlag = true;
        bool canWriteFlag = true;

        FieldDescriptor() = default;

        FieldDescriptor(String name, TypeId fieldTypeId, TypeId ownerTypeId, size_t offset, size_t size)
            : name(std::move(name))
            , fieldTypeId(fieldTypeId)
            , ownerTypeId(ownerTypeId)
            , offset(offset)
            , size(size)
        {
        }

        void* getRawPtr(void* instance) const
        {
            if (!instance)
            {
                return nullptr;
            }

            return static_cast<void*>(static_cast<char*>(instance) + offset);
        }

        void const* getRawPtr(void const* instance) const
        {
            if (!instance)
            {
                return nullptr;
            }

            return static_cast<void const*>(static_cast<char const*>(instance) + offset);
        }

        template <typename T>
        T* getPtr(void* instance) const
        {
            return static_cast<T*>(getRawPtr(instance));
        }

        template <typename T>
        T const* getPtr(void const* instance) const
        {
            return static_cast<T const*>(getRawPtr(instance));
        }

        template <typename T>
        T getValue(void const* instance) const
        {
            T const* ptr = getPtr<T>(instance);
            return ptr ? *ptr : T{};
        }

        template <typename T>
        void setValue(void* instance, T const& value) const
        {
            T* ptr = getPtr<T>(instance);
            if (ptr)
            {
                *ptr = value;
            }
        }

        bool canRead() const
        {
            return canReadFlag;
        }
        bool canWrite() const
        {
            return canWriteFlag;
        }
    };

    /// @brief Create a field descriptor from offset and size
    inline FieldDescriptor makeFieldDescriptor(
        String name,
        TypeId fieldTypeId,
        TypeId ownerTypeId,
        size_t offset,
        size_t size)
    {
        return FieldDescriptor(std::move(name), fieldTypeId, ownerTypeId, offset, size);
    }
}
