#pragma once

#include "Mosaic/Core/HashMap.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Core/TypeInfo/TypeDescriptor.hpp"
#include "Mosaic/Core/TypeInfo/TypeId.hpp"
#include "Mosaic/Core/TypeInfo/TypeName.hpp"
#include "Mosaic/Core/Foundation.hpp"

#include <functional>
#include <mutex>
#include <type_traits>

namespace Mosaic
{
    /// @brief Thread-safe singleton registry for all type information
    class TypeRegistry final
    {
    public:
        // Function callbacks removed from the registry API

        /// @brief Get the singleton instance
        static TypeRegistry& get();

        /// @brief Register a type descriptor
        /// @param descriptor The type descriptor to register (must be heap-allocated with ref count of 1)
        /// @return true if registered successfully, false if type already exists
        bool registerType(TypeDescriptor* descriptor);

        /// @brief Unregister a type by ID
        /// @param typeId The ID of the type to unregister
        /// @return true if unregistered successfully, false if type not found
        bool unregisterType(TypeId typeId);

        /// @brief Unregister a type by ID with control over descriptor release
        /// @param typeId The ID of the type to unregister
        /// @param releaseDescriptor If false, the descriptor memory is preserved
        /// @return true if unregistered successfully, false if type not found
        bool unregisterType(TypeId typeId, bool releaseDescriptor);

        /// @brief Find a type descriptor by ID
        /// @param typeId The type ID to search for
        /// @return Smart pointer to the type descriptor, or nullptr if not found
        TypeDescriptor const* findType(TypeId typeId) const;

        /// @brief Find a type descriptor by qualified name
        /// @param qualifiedName The qualified name to search for
        /// @return Smart pointer to the type descriptor, or nullptr if not found
        TypeDescriptor const* findType(String const& qualifiedName) const;

        /// @brief Get all registered types
        /// @return Vector of all registered type descriptors
        Vector<TypeDescriptor const*> getAllTypes() const;

        /// @brief Record definition site for a type declaration macro to detect conflicts
        /// @param typeId The type being declared
        /// @param file Source file of declaration
        /// @param line Source line of declaration
        void recordDefinition(TypeId typeId, char const* file, int line);

        /// @brief Get types matching specific traits
        /// @param requiredTraits The traits that types must have
        /// @return Vector of type descriptors matching the traits
        Vector<TypeDescriptor const*> getTypesWithTraits(TypeTraits requiredTraits) const;

        /// @brief Get types derived from a base type
        /// @param baseTypeId The base type ID
        /// @return Vector of type descriptors derived from the base type
        Vector<TypeDescriptor const*> getDerivedTypes(TypeId baseTypeId) const;

        /// @brief Check if a type is registered
        /// @param typeId The type ID to check
        /// @return true if the type is registered
        bool isTypeRegistered(TypeId typeId) const;

        /// @brief Get the number of registered types
        /// @return Number of registered types
        usize getTypeCount() const;

        /// @brief Clear all registered types (use with caution)
        void clearAll();

        // Registration/unregistration callbacks removed

        /// @brief Get concrete types that implement the given interface
        /// @tparam InterfaceT The interface type to find implementers for
        /// @return Vector of type IDs that implement the interface
        template <typename InterfaceT>
        Vector<TypeId> getConcreteImplementingTypes() const
        {
            std::lock_guard<std::recursive_mutex> lock(registryMutex);
            Vector<TypeId> result;

            TypeId interfaceId = getTypeId<InterfaceT>();

            for (auto const& [typeId, descriptor] : typesByIndex)
            {
                if (!descriptor->hasTraits(TypeTraits::Abstract) && descriptor->isDerivedFrom(interfaceId))
                {
                    result.append(typeId);
                }
            }

            return result;
        }

        /// @brief Get type name from type ID
        /// @param typeId The type ID
        /// @return Type name, or empty string if not found
        String getTypeNameFromId(TypeId typeId) const;

        /// @brief Get type ID from type name
        /// @param typeName The type name
        /// @return Type ID, or invalid ID if not found
        TypeId getTypeIdFromName(String const& typeName) const;

        /// @brief Register an additional alias name for an existing type
        /// @param typeId The TypeId of the existing registered type
        /// @param aliasName An additional name that should resolve to the same type
        void registerAlias(TypeId typeId, String const& aliasName);

        // Vector container helpers
        bool isVector(TypeId typeId) const;
        TypeId getVectorElementType(TypeId typeId) const;
        usize getVectorSize(TypeId typeId, void const* instance) const;
        void const* getVectorElementPointer(TypeId typeId, void const* instance, usize index) const;

        /// @brief Create an instance of a registered type
        /// @tparam T The type to create
        /// @return Pointer to new instance, or nullptr if type not registered or not constructible
        template <typename T>
        T* createInstance() const
        {
            std::lock_guard<std::recursive_mutex> lock(registryMutex);

            TypeId typeId = getTypeId<T>();
            auto iter = typesByIndex.find(typeId);
            if (iter == typesByIndex.end())
            {
                return nullptr;
            }

            auto* descriptor = iter->second;
            if (!descriptor->constructor)
            {
                return nullptr;
            }

            return static_cast<T*>(descriptor->constructor());
        }

        /// @brief Create an instance of a registered type by TypeId and cast to interface
        /// @tparam T The interface type to cast to
        /// @param typeId The TypeId of the concrete type to create
        /// @return Pointer to new instance cast to T, or nullptr if type not registered or not constructible
        template <typename T>
        T* createInstanceAs(TypeId typeId) const
        {
            std::lock_guard<std::recursive_mutex> lock(registryMutex);

            auto iter = typesByIndex.find(typeId);
            if (iter == typesByIndex.end())
            {
                return nullptr;
            }

            auto* descriptor = iter->second;
            if (!descriptor->constructor)
            {
                return nullptr;
            }

            return static_cast<T*>(descriptor->constructor());
        }

        /// @brief Destroy an instance using its type's destructor
        /// @param instance Pointer to the instance to destroy
        void destroyInstance(void* instance) const
        {
            if (!instance)
            {
                return;
            }

            // Find the type descriptor for this instance
            // Note: This is a simplified approach - in practice you might need to store type info with the instance
            for (auto const& [typeId, descriptor] : typesByIndex)
            {
                if (descriptor->destructor)
                {
                    // Try to destroy with this descriptor's destructor
                    // This is not ideal but works for the current use case
                    descriptor->destructor(instance);
                    break;
                }
            }
        }

        /// @brief Check if a type is registered (template version)
        /// @tparam T The type to check
        /// @return true if the type is registered
        template <typename T>
        bool isRegistered() const
        {
            return isTypeRegistered(getTypeId<T>());
        }

        /// @brief Iterate over all types with a callback
        /// @param callback Function to call for each type
        void forEachType(std::function<void(TypeDescriptor const*)> callback) const;

        /// @brief Get registry statistics
        struct Statistics
        {
            usize totalTypes = 0;
            usize classTypes = 0;
            usize enumTypes = 0;
            usize structTypes = 0;
            usize totalFields = 0;
            usize totalProperties = 0;
            usize totalEnumValues = 0;
        };

        Statistics getStatistics() const;

        /// @brief Check if a type is an enum
        /// @param typeId The type ID to check
        /// @return true if the type is an enum
        bool isEnum(TypeId typeId) const;

        /// @brief Check if a type is an enum (template version)
        /// @tparam T The type to check
        /// @return true if the type is an enum
        template <typename T>
        bool isEnum() const
        {
            return isEnum(getTypeId<T>());
        }

        /// @brief Convert enum value to string
        /// @param typeId The enum type ID
        /// @param value The enum value
        /// @return String representation of the enum value, or empty string if not found
        String enumValueToString(TypeId typeId, int64_t value) const;

        /// @brief Convert enum value to string (template version)
        /// @tparam T The enum type
        /// @param value The enum value
        /// @return String representation of the enum value, or empty string if not found
        template <typename T>
        String enumValueToString(T value) const
        {
            return enumValueToString(getTypeId<T>(), static_cast<int64_t>(value));
        }

        /// @brief Convert enum string to value
        /// @param typeId The enum type ID
        /// @param name The enum value name
        /// @return Optional containing the enum value, or empty if not found
        Optional<int64_t> enumStringToValue(TypeId typeId, String const& name) const;

        /// @brief Convert enum string to value (template version)
        /// @tparam T The enum type
        /// @param name The enum value name
        /// @return Optional containing the enum value, or empty if not found
        template <typename T>
        Optional<T> enumStringToValue(String const& name) const
        {
            auto value = enumStringToValue(getTypeId<T>(), name);
            return value ? Optional<T>(static_cast<T>(*value)) : nilOption;
        }

        /// @brief Module registration support for DLL load/unload
        struct ModuleRegistration
        {
            String moduleName;
            Vector<TypeId> registeredTypes;
        };

        // Module registration/context APIs are deprecated and no-ops
        void registerModule(String const&)
        {
        }
        void unregisterModule(String const&)
        {
        }
        Vector<String> getRegisteredModules() const
        {
            return {};
        }
        void setCurrentModuleContext(String const&)
        {
        }
        void clearCurrentModuleContext()
        {
        }

    private:
        TypeRegistry() = default;
        ~TypeRegistry() = default;

        // Non-copyable and non-movable
        TypeRegistry(TypeRegistry const&) = delete;
        TypeRegistry& operator=(TypeRegistry const&) = delete;
        TypeRegistry(TypeRegistry&&) = delete;
        TypeRegistry& operator=(TypeRegistry&&) = delete;

        mutable std::recursive_mutex registryMutex;
        HashMap<TypeId, TypeDescriptor*> typesByIndex;
        HashMap<String, TypeDescriptor*> typesByName;
        // Module registration tracking removed

        struct DefinitionOrigin
        {
            uint64 hash{};
            String file;
            int line{};
        };
        HashMap<TypeId, DefinitionOrigin> definitionOrigins;

        // Callbacks removed

        /// @brief Internal helper to remove type from indices
        void removeFromIndices(TypeDescriptor* descriptor);

        /// @brief Internal helper to add type to indices
        void addToIndices(TypeDescriptor* descriptor);
    };

    /// @brief RAII helper for automatic type unregistration
    class AutoTypeRegistration final
    {
    public:
        explicit AutoTypeRegistration(TypeDescriptor* descriptor)
            : typeId(descriptor ? descriptor->typeId : TypeId::Invalid)
        {
            if (descriptor)
            {
                registered = TypeRegistry::get().registerType(descriptor);
            }
        }

        ~AutoTypeRegistration()
        {
            if (registered && typeId.isValid())
            {
                TypeRegistry::get().unregisterType(typeId);
            }
        }

        /// @brief Check if the type was successfully registered
        bool isRegistered() const
        {
            return registered;
        }

        /// @brief Get the registered type ID
        TypeId getTypeId() const
        {
            return typeId;
        }

        // Non-copyable and non-movable for safety
        AutoTypeRegistration(AutoTypeRegistration const&) = delete;
        AutoTypeRegistration& operator=(AutoTypeRegistration const&) = delete;
        AutoTypeRegistration(AutoTypeRegistration&&) = delete;
        AutoTypeRegistration& operator=(AutoTypeRegistration&&) = delete;

    private:
        TypeId typeId;
        bool registered = false;
    };

    template <typename T>
    constexpr TypeTraits getTypeTraits();

    /// @brief Helper to create and register a type descriptor
    template <typename T>
    TypeDescriptor* createTypeDescriptor()
    {
        auto* descriptor = new TypeDescriptor(
            getTypeId<T>(),
            getFullyUnqualifiedTypeNameString<T>(),
            getQualifiedTypeNameString<T>(),
            sizeof(T),
            alignof(T),
            getTypeTraits<T>());

        // Heuristic: mark templates by name pattern to support containers and generic types
        if (descriptor->qualifiedName.contains('<') && descriptor->qualifiedName.contains('>'))
        {
            descriptor->traits |= TypeTraits::Template;
        }

        // Detect Vector-like containers that expose value_type, getCount(), and operator[]
        if constexpr (requires (T const& inst) { typename T::value_type; inst.getCount(); inst[static_cast<usize>(0)]; })
        {
            using ElementT = typename T::value_type;
            descriptor->vectorElementTypeId = getTypeId<ElementT>();

            descriptor->vectorGetSize = [](void const* instance) -> usize
            {
                auto const* vec = static_cast<T const*>(instance);
                return vec ? vec->getCount() : 0;
            };

            descriptor->vectorGetElementConst = [](void const* instance, usize index) -> void const*
            {
                auto const* vec = static_cast<T const*>(instance);

                if (!vec || index >= vec->getCount())
                {
                    return nullptr;
                }

                return &(*vec)[index];
            };

            descriptor->vectorGetElement = [](void* instance, usize index) -> void*
            {
                auto* vec = static_cast<T*>(instance);

                if (!vec || index >= vec->getCount())
                {
                    return nullptr;
                }

                return &(*vec)[index];
            };

            // Recompose display names using element descriptor aliases when available (only for Ark::Collections::Array)
            if (descriptor->qualifiedName.contains("Ark::Collections::Array<"))
            {
                String elementName;
                String elementQualified;

                if (auto* ed = TypeRegistry::get().findType(descriptor->vectorElementTypeId))
                {
                    elementName = ed->name;
                    elementQualified = ed->qualifiedName;
                }
                else
                {
                    elementName = getSimpleTypeNameString<ElementT>();
                    elementQualified = getQualifiedTypeNameString<ElementT>();
                }

                descriptor->name = String("Vector<") + elementName + ">";
                descriptor->qualifiedName = String("Ark::Collections::Array<") + elementQualified + ">";
            }
        }
        // Detect Optional-like containers that expose value_type, hasValue(), and getValue()
        else if constexpr (requires (T const& inst) { typename T::value_type; { inst.hasValue() } -> std::same_as<bool>; inst.getValue(); })
        {
            using ElementT = typename T::value_type;
            descriptor->vectorElementTypeId = getTypeId<ElementT>();

            descriptor->vectorGetSize = [](void const* instance) -> usize
            {
                auto const* opt = static_cast<T const*>(instance);
                return (opt && opt->hasValue()) ? static_cast<usize>(1) : static_cast<usize>(0);
            };

            descriptor->vectorGetElementConst = [](void const* instance, usize index) -> void const*
            {
                auto const* opt = static_cast<T const*>(instance);
                if (!opt || !opt->hasValue() || index != 0)
                {
                    return nullptr;
                }
                return &opt->getValue();
            };

            descriptor->vectorGetElement = [](void* instance, usize index) -> void*
            {
                auto* opt = static_cast<T*>(instance);
                if (!opt || !opt->hasValue() || index != 0)
                {
                    return nullptr;
                }
                return &opt->getValue();
            };

            // Recompose display names for Optional
            if (descriptor->qualifiedName.contains("Ark::Option<") || descriptor->qualifiedName.contains("std::optional<") || descriptor->qualifiedName.contains("Optional<"))
            {
                String elementName;
                String elementQualified;

                if (auto* ed = TypeRegistry::get().findType(descriptor->vectorElementTypeId))
                {
                    elementName = ed->name;
                    elementQualified = ed->qualifiedName;
                }
                else
                {
                    elementName = getSimpleTypeNameString<ElementT>();
                    elementQualified = getQualifiedTypeNameString<ElementT>();
                }

                descriptor->name = String("Optional<") + elementName + ">";
                descriptor->qualifiedName = String("Ark::Option<") + elementQualified + ">";
            }
        }

        // Set up instance management functions if applicable
        if constexpr (!std::is_reference_v<T> && !std::is_pointer_v<T> && std::is_default_constructible_v<T> && !std::is_abstract_v<T>)
        {
            descriptor->constructor = []() -> void*
            {
                return new T();
            };
        }

        if constexpr (!std::is_reference_v<T> && !std::is_pointer_v<T> && !std::is_abstract_v<T>)
        {
            descriptor->destructor = [](void* instance)
            {
                delete static_cast<T*>(instance);
            };
        }

        if constexpr (!std::is_reference_v<T> && !std::is_pointer_v<T> && std::is_copy_constructible_v<T> && !std::is_abstract_v<T>)
        {
            descriptor->copyConstructor = [](void const* instance) -> void*
            {
                return new T(*static_cast<T const*>(instance));
            };
        }

        return descriptor;
    }
}
