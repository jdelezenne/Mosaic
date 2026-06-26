#pragma once

#include "Mosaic/Core/Common.hpp"
#include "Mosaic/Core/TypeInfo/TypeInfo.hpp"

namespace Mosaic
{
    /// @brief Abstract base class for providers that contribute capabilities to Mosaic
    /// Providers encapsulate the logic for registering and unregistering contributions
    /// with the appropriate system services. Each provider type handles its own
    /// registration logic and knows which service to interact with.
    ///
    /// Providers are created by extension modules with "Info" structures containing
    /// the data to contribute, and the ExtensionService manages their lifecycle.
    class MOSAIC_API Provider
    {
    protected:
        Provider() = default;

    public:
        virtual ~Provider() = default;

        /// @brief Initialize the provider instance
        /// Called after construction to set up the provider's internal state
        /// @return true if initialization succeeded, false otherwise
        virtual bool initialize()
        {
            return true;
        }

        /// @brief Finalize the provider instance
        /// Called before destruction to clean up the provider's internal state
        /// This is where RAII cleanup should happen (e.g., stopping audio playback)
        virtual void finalize()
        {
        }

        /// @brief Register this provider's contributions with the appropriate services
        /// Each provider implementation knows which service to register with
        /// and handles all necessary setup logic
        virtual void registerContributions()
        {
        }

        /// @brief Unregister this provider's contributions from services
        /// Must cleanly remove all contributions that were registered,
        /// including closing associated views, removing commands, etc.
        virtual void unregisterContributions()
        {
        }

        MOSAIC_TYPE_INFO(Provider)
    };
}
