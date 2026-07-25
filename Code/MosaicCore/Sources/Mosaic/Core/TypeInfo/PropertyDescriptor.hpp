#pragma once

#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Core/TypeInfo/TypeId.hpp"
#include "Mosaic/Core/TypeInfo/AttributeDescriptor.hpp"

#include <functional>

namespace Mosaic
{
    /// @brief Data-only property descriptor with function-pointer accessors
    struct PropertyDescriptor final
    {
        using GetterRaw = std::function<void const*(void const* instance)>;
        using SetterRaw = std::function<bool(void* instance, void const* value)>;

        String name;
        TypeId propertyTypeId;
        TypeId ownerTypeId;
        bool isReadOnly = false;
        AttributeCollection attributes;
        GetterRaw getter = nullptr;
        SetterRaw setter = nullptr;

        bool canRead() const { return getter != nullptr; }
        bool canWrite() const { return setter != nullptr && !isReadOnly; }

        template<typename T>
        T getValue(void const* instance) const
        {
            if (!getter)
            {
                return T{};
            }
            void const* raw = getter(instance);
            return raw ? *static_cast<T const*>(raw) : T{};
        }

        template<typename T>
        bool setValue(void* instance, T const& value) const
        {
            return setter ? setter(instance, &value) : false;
        }
    };

    template<typename ClassType, typename PropertyType>
    inline PropertyDescriptor makePropertyDescriptor(
        String name,
        TypeId propertyTypeId,
        TypeId ownerTypeId,
        PropertyType (ClassType::*getter)() const,
        void (ClassType::*setter)(PropertyType const&) = nullptr)
    {
        PropertyDescriptor desc;
        desc.name = std::move(name);
        desc.propertyTypeId = propertyTypeId;
        desc.ownerTypeId = ownerTypeId;
        desc.isReadOnly = (setter == nullptr);
        desc.getter = [getter](void const* instance) -> void const*
        {
            if (!instance || !getter) return nullptr;
            auto const* obj = static_cast<ClassType const*>(instance);
            thread_local PropertyType temp;
            temp = (obj->*getter)();
            return &temp;
        };
        if (setter)
        {
            desc.setter = [setter](void* instance, void const* value) -> bool
            {
                if (!instance || !value) return false;
                auto* obj = static_cast<ClassType*>(instance);
                auto const* typed = static_cast<PropertyType const*>(value);
                (obj->*setter)(*typed);
                return true;
            };
        }
        return desc;
    }

    template<typename ClassType, typename PropertyType>
    inline PropertyDescriptor makePropertyDescriptor(
        String name,
        TypeId propertyTypeId,
        TypeId ownerTypeId,
        std::function<PropertyType(ClassType const&)> getter,
        std::function<void(ClassType&, PropertyType const&)> setter = nullptr)
    {
        PropertyDescriptor desc;
        desc.name = std::move(name);
        desc.propertyTypeId = propertyTypeId;
        desc.ownerTypeId = ownerTypeId;
        desc.isReadOnly = !static_cast<bool>(setter);
        desc.getter = [getter = std::move(getter)](void const* instance) -> void const*
        {
            if (!instance || !getter) return nullptr;
            auto const* obj = static_cast<ClassType const*>(instance);
            thread_local PropertyType temp;
            temp = getter(*obj);
            return &temp;
        };
        if (setter)
        {
            desc.setter = [setter = std::move(setter)](void* instance, void const* value) -> bool
            {
                if (!instance || !value) return false;
                auto* obj = static_cast<ClassType*>(instance);
                auto const* typed = static_cast<PropertyType const*>(value);
                setter(*obj, *typed);
                return true;
            };
        }
        return desc;
    }
}
