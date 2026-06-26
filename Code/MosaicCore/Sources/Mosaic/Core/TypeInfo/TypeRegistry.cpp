#include "Mosaic/Core/TypeInfo/TypeRegistry.hpp"

#include "Mosaic/Core/Assert.hpp"
#include "Mosaic/Extensions/ExtensionService.hpp"

#include <algorithm>
#include <functional>

namespace Mosaic
{
    // Module context removed
    TypeRegistry& TypeRegistry::get()
    {
        static TypeRegistry instance;
        return instance;
    }

    bool TypeRegistry::registerType(TypeDescriptor* descriptor)
    {
        if (!descriptor)
        {
            return false;
        }

        std::lock_guard<std::recursive_mutex> lock(registryMutex);

        // No module context

        // Check if type already exists
        auto const existingIt = typesByIndex.find(descriptor->typeId);
        if (existingIt != typesByIndex.end())
        {
            // Do not release the descriptor here; it is managed as a shared static per type
            return false;
        }

        // Add to indices
        addToIndices(descriptor);

        // No module association or callbacks

        return true;
    }

    bool TypeRegistry::unregisterType(TypeId typeId)
    {
        if (!typeId.isValid())
        {
            return false;
        }

        std::lock_guard<std::recursive_mutex> lock(registryMutex);

        auto it = typesByIndex.find(typeId);
        if (it == typesByIndex.end())
        {
            return false;
        }

        TypeDescriptor* descriptor = it->second;

        // Remove from indices
        removeFromIndices(descriptor);

        // No callbacks

        // Release the descriptor reference
        descriptor->release();

        return true;
    }

    bool TypeRegistry::unregisterType(TypeId typeId, bool releaseDescriptor)
    {
        if (!typeId.isValid())
        {
            return false;
        }

        std::lock_guard<std::recursive_mutex> lock(registryMutex);

        auto it = typesByIndex.find(typeId);
        if (it == typesByIndex.end())
        {
            return false;
        }

        TypeDescriptor* descriptor = it->second;

        // Remove from indices
        removeFromIndices(descriptor);

        // Optionally skip releasing descriptor memory (for forced cleanup on flaky unload)
        if (releaseDescriptor)
        {
            descriptor->release();
        }

        return true;
    }

    TypeDescriptor const* TypeRegistry::findType(TypeId typeId) const
    {
        if (!typeId.isValid())
        {
            return nullptr;
        }

        std::lock_guard<std::recursive_mutex> lock(registryMutex);

        auto it = typesByIndex.find(typeId);
        if (it != typesByIndex.end())
        {
            return it->second;
        }

        return nullptr;
    }

    TypeDescriptor const* TypeRegistry::findType(String const& qualifiedName) const
    {
        if (qualifiedName.isEmpty())
        {
            return nullptr;
        }

        std::lock_guard<std::recursive_mutex> lock(registryMutex);

        auto it = typesByName.find(qualifiedName);
        if (it != typesByName.end())
        {
            return it->second;
        }

        return nullptr;
    }

    Vector<TypeDescriptor const*> TypeRegistry::getAllTypes() const
    {
        std::lock_guard<std::recursive_mutex> lock(registryMutex);

        Vector<TypeDescriptor const*> result;
        result.reserve(typesByIndex.getCount());

        for (auto const& [typeId, descriptor] : typesByIndex)
        {
            result.pushLast(descriptor);
        }

        return result;
    }

    void TypeRegistry::recordDefinition(TypeId typeId, char const* file, int line)
    {
        if (!typeId.isValid())
        {
            return;
        }
        std::lock_guard<std::recursive_mutex> lock(registryMutex);
        uint64 h = 1469598103934665603ull; // FNV1a 64
        auto hashByte = [&](unsigned char b)
        {
            h ^= b;
            h *= 1099511628211ull;
        };

        for (char const* p = file; p && *p; ++p)
            hashByte(static_cast<unsigned char>(*p));
        for (int i = 0; i < 4; ++i)
            hashByte(static_cast<unsigned char>((line >> (i * 8)) & 0xFF));

        auto it = definitionOrigins.find(typeId);
        if (it == definitionOrigins.end())
        {
            definitionOrigins[typeId] = DefinitionOrigin{h, String(file), line};
            return;
        }

        // If same file/line hash, treat as duplicate from same TU/DLL and ignore
        if (it->second.hash == h)
        {
            return;
        }

        // Conflict: multiple distinct definition sites for same typeId
        // MOSAIC_VERIFY(false, "TypeRegistry", "Conflicting type definition for ID {}: first at {}:{}, now at {}:{}", typeId.value, it->second.file, it->second.line, file, line);
    }

    Vector<TypeDescriptor const*> TypeRegistry::getTypesWithTraits(TypeTraits requiredTraits) const
    {
        std::lock_guard<std::recursive_mutex> lock(registryMutex);

        Vector<TypeDescriptor const*> result;

        for (auto const& [typeId, descriptor] : typesByIndex)
        {
            if (descriptor->hasTraits(requiredTraits))
            {
                result.pushLast(descriptor);
            }
        }

        return result;
    }

    Vector<TypeDescriptor const*> TypeRegistry::getDerivedTypes(TypeId baseTypeId) const
    {
        if (!baseTypeId.isValid())
        {
            return {};
        }

        std::lock_guard<std::recursive_mutex> lock(registryMutex);

        Vector<TypeDescriptor const*> result;

        for (auto const& [typeId, descriptor] : typesByIndex)
        {
            if (descriptor->isDerivedFrom(baseTypeId))
            {
                result.pushLast(descriptor);
            }
        }

        return result;
    }

    bool TypeRegistry::isTypeRegistered(TypeId typeId) const
    {
        if (!typeId.isValid())
        {
            return false;
        }

        std::lock_guard<std::recursive_mutex> lock(registryMutex);
        return typesByIndex.find(typeId) != typesByIndex.end();
    }

    size_t TypeRegistry::getTypeCount() const
    {
        std::lock_guard<std::recursive_mutex> lock(registryMutex);
        return typesByIndex.getCount();
    }

    void TypeRegistry::clearAll()
    {
        std::lock_guard<std::recursive_mutex> lock(registryMutex);

        // Release all descriptors
        for (auto const& [typeId, descriptor] : typesByIndex)
        {
            descriptor->release();
        }

        typesByIndex.removeAll();

        typesByName.removeAll();
        // No module registrations to clear
    }

    // Callback setters removed

    void TypeRegistry::forEachType(std::function<void(TypeDescriptor const*)> callback) const
    {
        if (!callback)
        {
            return;
        }

        std::lock_guard<std::recursive_mutex> lock(registryMutex);

        for (auto const& [typeId, descriptor] : typesByIndex)
        {
            callback(descriptor);
        }
    }

    TypeRegistry::Statistics TypeRegistry::getStatistics() const
    {
        std::lock_guard<std::recursive_mutex> lock(registryMutex);

        Statistics stats;
        stats.totalTypes = typesByIndex.getCount();

        for (auto const& [typeId, descriptor] : typesByIndex)
        {
            if (descriptor->hasTraits(TypeTraits::Class))
            {
                stats.classTypes++;
            }
            else if (descriptor->hasTraits(TypeTraits::Struct))
            {
                stats.structTypes++;
            }
            else if (descriptor->hasTraits(TypeTraits::Enum))
            {
                stats.enumTypes++;
            }

            stats.totalFields += descriptor->fields.getCount();
            stats.totalProperties += descriptor->properties.getCount();
            stats.totalEnumValues += descriptor->enumValues.getCount();
        }

        return stats;
    }

    // Module registration APIs are declared as inline no-ops in the header

    void TypeRegistry::removeFromIndices(TypeDescriptor* descriptor)
    {
        if (!descriptor)
        {
            return;
        }

        // Remove from type indices
        typesByIndex.remove(descriptor->typeId);

        typesByName.remove(descriptor->qualifiedName);

        // No module registrations to update
    }

    void TypeRegistry::addToIndices(TypeDescriptor* descriptor)
    {
        if (!descriptor)
        {
            return;
        }

        // Add to type indices
        typesByIndex[descriptor->typeId] = descriptor;

        typesByName[descriptor->qualifiedName] = descriptor;
    }

    bool TypeRegistry::isEnum(TypeId typeId) const
    {
        std::lock_guard<std::recursive_mutex> lock(registryMutex);

        auto it = typesByIndex.find(typeId);
        if (it == typesByIndex.end())
        {
            return false;
        }

        return it->second->hasTraits(TypeTraits::Enum);
    }

    String TypeRegistry::enumValueToString(TypeId typeId, int64_t value) const
    {
        std::lock_guard<std::recursive_mutex> lock(registryMutex);

        auto it = typesByIndex.find(typeId);
        if (it == typesByIndex.end())
        {
            return "";
        }

        auto* descriptor = it->second;
        auto* enumValue = descriptor->findEnumValue(value);
        return enumValue ? enumValue->name : "";
    }

    Optional<int64_t> TypeRegistry::enumStringToValue(TypeId typeId, String const& name) const
    {
        std::lock_guard<std::recursive_mutex> lock(registryMutex);

        auto it = typesByIndex.find(typeId);
        if (it == typesByIndex.end())
        {
            return std::nullopt;
        }

        auto* descriptor = it->second;
        auto* enumValue = descriptor->findEnumValue(name);
        return enumValue ? Optional<int64_t>(enumValue->value) : std::nullopt;
    }

    String TypeRegistry::getTypeNameFromId(TypeId typeId) const
    {
        std::lock_guard<std::recursive_mutex> lock(registryMutex);

        auto it = typesByIndex.find(typeId);
        if (it == typesByIndex.end())
        {
            return "";
        }

        return it->second->qualifiedName;
    }

    TypeId TypeRegistry::getTypeIdFromName(String const& typeName) const
    {
        std::lock_guard<std::recursive_mutex> lock(registryMutex);

        auto it = typesByName.find(typeName);
        if (it == typesByName.end())
        {
            return TypeId::Invalid;
        }

        return it->second->typeId;
    }

    void TypeRegistry::registerAlias(TypeId typeId, String const& aliasName)
    {
        if (!typeId.isValid() || aliasName.isEmpty())
        {
            return;
        }

        std::lock_guard<std::recursive_mutex> lock(registryMutex);

        auto it = typesByIndex.find(typeId);
        if (it == typesByIndex.end())
        {
            return;
        }

        typesByName[aliasName] = it->second;
    }

    bool TypeRegistry::isVector(TypeId typeId) const
    {
        std::lock_guard<std::recursive_mutex> lock(registryMutex);
        auto it = typesByIndex.find(typeId);
        if (it == typesByIndex.end())
        {
            return false;
        }
        auto* d = it->second;
        return d->isVector();
    }

    TypeId TypeRegistry::getVectorElementType(TypeId typeId) const
    {
        std::lock_guard<std::recursive_mutex> lock(registryMutex);
        auto it = typesByIndex.find(typeId);
        if (it == typesByIndex.end())
        {
            return TypeId::Invalid;
        }
        auto* d = it->second;
        return d->vectorElementTypeId;
    }

    size_t TypeRegistry::getVectorSize(TypeId typeId, void const* instance) const
    {
        std::lock_guard<std::recursive_mutex> lock(registryMutex);
        auto it = typesByIndex.find(typeId);
        if (it == typesByIndex.end())
        {
            return 0;
        }
        auto* d = it->second;
        return d->getVectorSize(instance);
    }

    void const* TypeRegistry::getVectorElementPointer(TypeId typeId, void const* instance, size_t index) const
    {
        std::lock_guard<std::recursive_mutex> lock(registryMutex);
        auto it = typesByIndex.find(typeId);
        if (it == typesByIndex.end())
        {
            return nullptr;
        }
        auto* d = it->second;
        return d->getVectorElementPointer(instance, index);
    }
}
