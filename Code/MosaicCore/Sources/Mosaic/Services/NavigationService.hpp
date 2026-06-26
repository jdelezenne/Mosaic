#pragma once

#include "Mosaic/Core/CallbackManager.hpp"

#include <functional>

namespace Mosaic
{
    struct NavigationEntry
    {
        String viewId;
        explicit NavigationEntry(String const& viewId)
            : viewId(viewId)
        {
        }
    };

    class NavigationService final
    {
    public:
        using NavigationCallback = std::function<void(String const& viewId)>;

    private:
        Vector<NavigationEntry> history;
        size_t currentIndex = 0;
        bool hasValidHistory = false;
        bool isNavigatingProgrammatically = false;  // Flag to prevent adding entries during back/forward

        // Callbacks
        Delegate<void(String const&)> navigationCallbacks;

    public:
        NavigationService() = default;
        ~NavigationService() = default;

        // Navigation control
        bool canNavigateBack() const;
        bool canNavigateForward() const;

        bool navigateBack();
        bool navigateForward();

        // Command system integration
        bool canExecuteBackCommand() const
        {
            return canNavigateBack();
        }
        bool canExecuteForwardCommand() const
        {
            return canNavigateForward();
        }

        // History management
        void addEntry(String const& viewId);
        void removeEntry(String const& viewId);
        void updateCurrentPosition(size_t newIndex);
        void discardForwardHistory();
        size_t findEntryIndex(String const& viewId) const;
        void clear();

        // Current state
        NavigationEntry const* getCurrentEntry() const;

        size_t getHistorySize() const
        {
            return history.getCount();
        }

        size_t getCurrentIndex() const
        {
            return currentIndex;
        }

        // Callbacks
        CallbackHandle addNavigationCallback(NavigationCallback callback)
        {
            return navigationCallbacks.add(std::move(callback));
        }

        bool removeNavigationCallback(CallbackHandle handle)
        {
            return navigationCallbacks.remove(handle);
        }

        Vector<NavigationEntry> const& getHistory() const
        {
            return history;
        }

    private:
    };
}
