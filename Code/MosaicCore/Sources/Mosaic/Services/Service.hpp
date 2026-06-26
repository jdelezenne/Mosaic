#pragma once

#include "Mosaic/Services/ServiceContainer.hpp"

namespace Mosaic
{
    /// @brief Base interface for all services that require lifecycle management
    /// Services implementing this interface will have their finalize() method called
    /// automatically during application shutdown, before any dependencies are destroyed.
    class Service
    {
    public:
        virtual ~Service() = default;

        /// @brief Initialize the service
        /// @return true if initialization succeeded, false otherwise
        virtual bool initialize() = 0;

        /// @brief Finalize the service and clean up resources
        /// Called automatically during shutdown while dependencies are still available
        virtual void finalize() = 0;

        /// @brief Check if the service is initialized
        virtual bool isInitialized() const = 0;
    };
}
