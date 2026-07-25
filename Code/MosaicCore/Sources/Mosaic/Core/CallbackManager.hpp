#pragma once

#include "Mosaic/Core/Common.hpp"
#include "Mosaic/Core/Logging.hpp"

#include "Mosaic/Core/Foundation.hpp"

#include <functional>

namespace Mosaic
{
    /// @brief Handle type for individual callback management
    using CallbackHandle = usize;
    constexpr CallbackHandle INVALID_CALLBACK_HANDLE = 0;

    /// @brief Generic callback manager with handle-based registration/unregistration
    /// @tparam CallbackType Function signature (e.g., std::function<void(int)>)
    template <typename CallbackType>
    class CallbackManager final
    {
        MOSAIC_NON_COPYABLE(CallbackManager)

    private:
        HashMap<CallbackHandle, CallbackType> callbacks;
        CallbackHandle nextHandle = 1; // Start from 1, 0 is invalid
        bool finalized = false;

    public:
        CallbackManager() = default;
        ~CallbackManager() = default;

        /// @brief Register a callback and get a handle for later removal
        /// @param callback Function to register
        /// @return Handle that can be used to unregister this specific callback
        CallbackHandle add(CallbackType callback)
        {
            if (!callback || finalized)
            {
                return INVALID_CALLBACK_HANDLE;
            }

            CallbackHandle handle = nextHandle++;
            callbacks.emplace(handle, std::move(callback));
            return handle;
        }

        /// @brief Unregister a specific callback by handle
        /// @param handle Handle returned from add()
        /// @return true if callback was found and removed
        bool remove(CallbackHandle handle)
        {
            if (handle == INVALID_CALLBACK_HANDLE || finalized)
            {
                return false;
            }

            return callbacks.remove(handle) > 0;
        }

        /// @brief Call all registered callbacks with the provided arguments
        /// @tparam Args Argument types (automatically deduced)
        /// @param args Arguments to pass to each callback
        template <typename... Args>
        void trigger(Args&&... args)
        {
            if (finalized)
            {
                return;
            }

            // Take a snapshot to avoid iterator invalidation if callbacks mutate registration
            Vector<CallbackType> snapshot;
            snapshot.reserve(callbacks.getCount());

            for (auto const& entry : callbacks)
            {
                if (entry.second)
                {
                    snapshot.append(entry.second);
                }
            }

            for (auto& callback : snapshot)
            {
                try
                {
                    callback(std::forward<Args>(args)...);
                }
                catch (std::exception const& e)
                {
                    MOSAIC_LOG_ERROR("CallbackManager", "Exception in callback: {}", e.what());
                }
                catch (...)
                {
                    MOSAIC_LOG_ERROR("CallbackManager", "Unknown exception in callback");
                }
            }
        }

        /// @brief Clear all registered callbacks (used during finalization)
        void removeAll()
        {
            callbacks.removeAll();
        }

        /// @brief Mark as finalized - prevents new registrations and triggers
        void finalize()
        {
            finalized = true;
            removeAll();
        }

        /// @brief Get number of registered callbacks
        usize getCount() const
        {
            return callbacks.getCount();
        }

        /// @brief Check if any callbacks are registered
        bool isEmpty() const
        {
            return callbacks.isEmpty();
        }

        /// @brief Check if finalized
        bool isFinalized() const
        {
            return finalized;
        }
    };

    /// @brief Helper to create callback managers with cleaner syntax
    template <typename Signature>
    using Delegate = CallbackManager<std::function<Signature>>;
}
