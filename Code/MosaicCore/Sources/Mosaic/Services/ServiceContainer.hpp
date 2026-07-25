#pragma once

#include "Mosaic/Core/Assert.hpp"
#include "Mosaic/Core/Common.hpp"
#include "Mosaic/Core/Function.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/Foundation.hpp"

#include <type_traits>
#include <typeindex>

namespace Mosaic
{
    class Service;

    class ServiceContainer final
    {
    private:
        friend struct ServiceContext;

        static ServiceContainer* globalInstance;

        HashMap<std::type_index, UniquePtr<void, Function<void(void*)>>> services;
        HashMap<std::type_index, void*> servicePointers;
        Vector<Service*> finalizableServices; // Track services that implement IService

        // Only ServiceContext can manage the global instance
        static void setInstance(ServiceContainer* container);
        static void clearInstance();

    public:
        ServiceContainer() = default;
        ~ServiceContainer() = default;

        MOSAIC_NON_COPYABLE_NON_MOVABLE(ServiceContainer)

        // Register service by raw pointer
        template <typename T>
        void registerServiceRaw(T* service)
        {
            if (service == nullptr)
            {
                return;
            }

            auto typeIndex = std::type_index(typeid(T));

            MOSAIC_ASSERT(
                !hasService<T>(),
                "ServiceContainer",
                "Cannot register service '{}': service already exists. Unregister first using unregisterService<{}>()",
                typeid(T).name(),
                typeid(T).name());

            servicePointers[typeIndex] = service;
        }

        // Register service by concrete type only
        template <typename T>
        std::enable_if_t<!std::is_abstract_v<T>, void>
        registerService(std::unique_ptr<T> service)
        {
            if (service == nullptr)
            {
                return;
            }

            auto typeIndex = std::type_index(typeid(T));

            MOSAIC_ASSERT(!hasService<T>(),
                          "ServiceContainer",
                          "Cannot register service '{}': service already exists.",
                          typeid(T).name());

            T* rawPtr = service.get();

            // Track services that implement IService for lifecycle management
            if constexpr (std::is_base_of_v<Service, T>)
            {
                finalizableServices.append(static_cast<Service*>(rawPtr));
            }

            // Custom deleter that knows the actual type
            auto deleter = [](void* ptr)
            {
                delete static_cast<T*>(ptr);
            };

            services[typeIndex] = std::unique_ptr<void, std::function<void(void*)>>(service.release(), deleter);
            servicePointers[typeIndex] = rawPtr;
        }

        template <typename T, typename... Args>
        void registerService(Args&&... args)
        {
            registerService(Mosaic::makeUnique<T>(std::forward<Args>(args)...));
        }

        // Register service by interface and implementation type
        template <typename TInterface, typename TImplementation>
        std::enable_if_t<std::is_base_of_v<TInterface, TImplementation> &&
                             !std::is_same_v<TInterface, TImplementation>,
                         void>
        registerService(std::unique_ptr<TImplementation> service)
        {
            if (service == nullptr)
            {
                return;
            }

            auto interfaceIndex = std::type_index(typeid(TInterface));
            auto implementationIndex = std::type_index(typeid(TImplementation));

            MOSAIC_ASSERT(
                !hasService<TInterface>(),
                "ServiceContainer",
                "Cannot register service '{}': interface already has a service registered. Unregister first using unregisterService<{}>()",
                typeid(TInterface).name(),
                typeid(TInterface).name());

            MOSAIC_ASSERT(
                !hasService<TImplementation>(),
                "ServiceContainer",
                "Cannot register service '{}': implementation already has a service registered. Unregister first using unregisterService<{}>()",
                typeid(TImplementation).name(),
                typeid(TImplementation).name());

            TInterface* interfacePtr = service.get();
            TImplementation* implementationPtr = service.get();

            // Custom deleter that knows the actual implementation type
            auto deleter = [](void* ptr)
            {
                delete static_cast<TImplementation*>(ptr);
            };

            auto uniquePtr = std::unique_ptr<void, std::function<void(void*)>>(service.release(), deleter);

            // Store under both interface and implementation type indices
            services[implementationIndex] = std::move(uniquePtr);
            servicePointers[interfaceIndex] = interfacePtr;
            servicePointers[implementationIndex] = implementationPtr;
        }

        template <typename TInterface, typename TImplementation, typename... Args>
        std::enable_if_t<std::is_base_of_v<TInterface, TImplementation> &&
                             !std::is_same_v<TInterface, TImplementation>,
                         void>
        registerService(Args&&... args)
        {
            registerService(Mosaic::makeUnique<TImplementation>(std::forward<Args>(args)...));
        }

        // Register service with explicit interface type and deduced implementation type
        // Usage: registerServiceAs<IInterface>(Mosaic::makeUnique<Implementation>())
        template <typename TInterface, typename TImplementation>
        std::enable_if_t<std::is_abstract_v<TInterface> &&
                             std::is_base_of_v<TInterface, TImplementation>,
                         void>
        registerServiceAs(std::unique_ptr<TImplementation> service)
        {
            if (service == nullptr)
            {
                return;
            }

            auto interfaceIndex = std::type_index(typeid(TInterface));
            auto implementationIndex = std::type_index(typeid(TImplementation));

            MOSAIC_ASSERT(
                !hasService<TInterface>(),
                "ServiceContainer",
                "Cannot register service '{}': interface already has a service registered. Unregister first using unregisterService<{}>()",
                typeid(TInterface).name(),
                typeid(TInterface).name());

            MOSAIC_ASSERT(
                !hasService<TImplementation>(),
                "ServiceContainer",
                "Cannot register service '{}': implementation already has a service registered. Unregister first using unregisterService<{}>()",
                typeid(TImplementation).name(),
                typeid(TImplementation).name());

            TInterface* interfacePtr = service.get();
            TImplementation* implementationPtr = service.get();

            // Track services that implement IService for lifecycle management
            if constexpr (std::is_base_of_v<Service, TImplementation>)
            {
                finalizableServices.append(static_cast<Service*>(implementationPtr));
            }

            // Custom deleter that knows the actual implementation type
            auto deleter = [](void* ptr)
            {
                delete static_cast<TImplementation*>(ptr);
            };

            auto uniquePtr = std::unique_ptr<void, std::function<void(void*)>>(service.release(), deleter);

            // Store under both interface and implementation type indices
            services[implementationIndex] = std::move(uniquePtr);
            servicePointers[interfaceIndex] = interfacePtr;
            servicePointers[implementationIndex] = implementationPtr;
        }

        // Unregister service by type
        template <typename T>
        void unregisterService()
        {
            auto typeIndex = std::type_index(typeid(T));
            services.remove(typeIndex);
            servicePointers.remove(typeIndex);
        }

        // Check if service is registered
        template <typename T>
        bool hasService() const
        {
            auto typeIndex = std::type_index(typeid(T));
            return servicePointers.find(typeIndex) != servicePointers.end();
        }

        // Get service by type
        template <typename T>
        T* tryGetService() const
        {
            auto typeIndex = std::type_index(typeid(T));
            auto iter = servicePointers.find(typeIndex);

            return (iter != servicePointers.end()) ? static_cast<T*>(iter->second) : nullptr;
        }

        // Get service by type
        template <typename T>
        T& getService() const
        {
            auto typeIndex = std::type_index(typeid(T));
            auto iter = servicePointers.find(typeIndex);

            MOSAIC_ABORT(
                iter != servicePointers.end(),
                "ServiceContainer",
                "Required service '{}' not available",
                typeid(T).name());

            return *static_cast<T*>(iter->second);
        }

        // Global access
        static ServiceContainer& get();

        static bool hasInstance();

        // Clear all services
        void clear();

        // Get count of registered services
        usize getServiceCount() const
        {
            return services.getCount();
        }

        // Initialize all services that implement IService interface
        bool initializeServices();

        // Finalize all services that implement IService interface
        void finalizeServices();
    };

    // Manage the ServiceContainer global instance
    struct ServiceContext final
    {
    public:
        explicit ServiceContext(ServiceContainer& container);
        ~ServiceContext();

        MOSAIC_NON_COPYABLE_NON_MOVABLE(ServiceContext)
    };

    template <typename Type>
    constexpr bool hasService()
    {
        return ServiceContainer::get().hasService<Type>();
    }

    template <typename Type>
    constexpr Type* tryGetService()
    {
        return ServiceContainer::get().tryGetService<Type>();
    }

    template <typename Type>
    constexpr Type& getService()
    {
        return ServiceContainer::get().getService<Type>();
    }
}

#define MOSAIC_HAS_SERVICE(Type) \
    Mosaic::ServiceContainer::get().hasService<Type>()

#define MOSAIC_SERVICE(Type) \
    Mosaic::ServiceContainer::get().tryGetService<Type>()

// Store a service reference; otherwise asserts
#define MOSAIC_REQUIRE_SERVICE(Value, Type) \
    auto& Value = Mosaic::getService<Type>();

// Check if a service is available, and store its reference; otherwise logs and returns false
#define MOSAIC_FIND_SERVICE(Type)                                                  \
    auto Value = Mosaic::tryGetService<Type>();                                    \
    if (Value == nullptr)                                                          \
    {                                                                              \
        MOSAIC_LOG_ERROR("Service", "Required service '{}' not available", #Type); \
        return false;                                                              \
    }

// Run a block with `service` bound if the service exists.
// Pass a compound statement: MOSAIC_WITH_SERVICE(Type, { ... });
#define MOSAIC_WITH_SERVICE(Type, ...)                 \
    if (auto* service = Mosaic::tryGetService<Type>()) \
    __VA_ARGS__

// Run statements with `service` bound; log and return false if missing.
// Pass statements: MOSAIC_WITH_REQUIRE_SERVICE(Type, stmt; stmt;);
#define MOSAIC_WITH_REQUIRE_SERVICE(Type, ...)                                     \
    if (auto* service = Mosaic::tryGetService<Type>(); service == nullptr)         \
    {                                                                              \
        MOSAIC_LOG_ERROR("Service", "Required service '{}' not available", #Type); \
        return false;                                                              \
    }                                                                              \
    else                                                                           \
    {                                                                              \
        __VA_ARGS__                                                                \
    }
