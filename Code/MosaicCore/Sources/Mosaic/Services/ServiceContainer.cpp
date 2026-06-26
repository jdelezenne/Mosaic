#include "Mosaic/Services/ServiceContainer.hpp"

#include "Mosaic/Core/Assert.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Services/Service.hpp"

namespace Mosaic
{
    ServiceContainer* ServiceContainer::globalInstance = nullptr;

    void ServiceContainer::clearInstance()
    {
        globalInstance = nullptr;
    }

    void ServiceContainer::setInstance(ServiceContainer* container)
    {
        MOSAIC_ASSERT(
            container != nullptr,
            "ServiceContainer",
            "Cannot set ServiceContainer instance: container is null");

        MOSAIC_ASSERT(
            globalInstance == nullptr,
            "ServiceContainer",
            "Cannot set ServiceContainer instance: instance already exists");

        globalInstance = container;
    }

    ServiceContainer& ServiceContainer::get()
    {
        MOSAIC_ABORT(
            globalInstance != nullptr,
            "ServiceContainer",
            "ServiceContainer not initialized.");

        return *globalInstance;
    }

    bool ServiceContainer::hasInstance()
    {
        return globalInstance != nullptr;
    }

    bool ServiceContainer::initializeServices()
    {
        MOSAIC_LOG_DEBUG("ServiceContainer", "Initializing {} services that implement Service", finalizableServices.getCount());

        bool allInitialized = true;

        // Initialize all services in order of registration (FIFO)
        for (Service* service : finalizableServices)
        {
            if (service != nullptr && !service->isInitialized())
            {
                try
                {
                    MOSAIC_LOG_DEBUG("ServiceContainer", "Initializing service");

                    if (!service->initialize())
                    {
                        MOSAIC_LOG_ERROR("ServiceContainer", "Service initialization failed");
                        allInitialized = false;
                    }
                }
                catch (std::exception const& e)
                {
                    MOSAIC_LOG_ERROR("ServiceContainer", "Exception during service initialization: {}", e.what());
                    allInitialized = false;
                }
                catch (...)
                {
                    MOSAIC_LOG_ERROR("ServiceContainer", "Unknown exception during service initialization");
                    allInitialized = false;
                }
            }
        }

        return allInitialized;
    }

    void ServiceContainer::finalizeServices()
    {
        MOSAIC_LOG_DEBUG("ServiceContainer", "Finalizing {} services that implement Service", finalizableServices.getCount());

        // Finalize all services in reverse order of registration (LIFO)
        // This ensures that dependencies are still available when services finalize
        for (auto iter = finalizableServices.rbegin(); iter != finalizableServices.rend(); ++iter)
        {
            Service* service = *iter;
            if (service != nullptr && service->isInitialized())
            {
                try
                {
                    MOSAIC_LOG_DEBUG("ServiceContainer", "Finalizing service");
                    service->finalize();
                }
                catch (std::exception const& e)
                {
                    MOSAIC_LOG_ERROR("ServiceContainer", "Exception during service finalization: {}", e.what());
                }
                catch (...)
                {
                    MOSAIC_LOG_ERROR("ServiceContainer", "Unknown exception during service finalization");
                }
            }
        }

        finalizableServices.removeAll();
    }

    void ServiceContainer::clear()
    {
        MOSAIC_LOG_DEBUG("ServiceContainer", "Clearing {} services", services.getCount());

        servicePointers.removeAll();
        services.removeAll();
        finalizableServices.removeAll();
    }

    ServiceContext::ServiceContext(ServiceContainer& container)
    {
        ServiceContainer::setInstance(&container);
    }

    ServiceContext::~ServiceContext()
    {
        ServiceContainer::clearInstance();
    }
}
