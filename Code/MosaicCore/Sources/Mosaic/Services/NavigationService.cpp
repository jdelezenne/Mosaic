#include "Mosaic/Services/NavigationService.hpp"

#include <algorithm>

namespace Mosaic
{
    bool NavigationService::canNavigateBack() const
    {
        return hasValidHistory && currentIndex > 0;
    }

    bool NavigationService::canNavigateForward() const
    {
        return hasValidHistory && currentIndex < history.getCount() - 1;
    }

    bool NavigationService::navigateBack()
    {
        if (!canNavigateBack())
        {
            return false;
        }

        --currentIndex;
        NavigationEntry const& entry = history[currentIndex];

        // Set flag to prevent adding new entries during programmatic navigation
        isNavigatingProgrammatically = true;

        navigationCallbacks.trigger(entry.viewId);

        // Reset flag after navigation callback completes
        isNavigatingProgrammatically = false;

        return true;
    }

    bool NavigationService::navigateForward()
    {
        if (!canNavigateForward())
        {
            return false;
        }

        ++currentIndex;
        NavigationEntry const& entry = history[currentIndex];

        // Set flag to prevent adding new entries during programmatic navigation
        isNavigatingProgrammatically = true;

        navigationCallbacks.trigger(entry.viewId);

        // Reset flag after navigation callback completes
        isNavigatingProgrammatically = false;

        return true;
    }

    void NavigationService::addEntry(String const& viewId)
    {
        // Skip adding entries during programmatic navigation (back/forward)
        if (isNavigatingProgrammatically)
        {
            return;
        }

        // Don't add duplicates of the current entry
        if (hasValidHistory && currentIndex < history.getCount())
        {
            NavigationEntry const& current = history[currentIndex];
            if (current.viewId == viewId)
            {
                return;
            }
        }

        // Remove any entries after current position (user navigated back then opened new document)
        if (hasValidHistory && currentIndex < history.getCount() - 1)
        {
            history.removeRange(history.begin() + currentIndex + 1, history.end());
        }

        // Add new entry
        history.emplaceLast(viewId);
        currentIndex = history.getCount() - 1;
        hasValidHistory = true;
    }

    void NavigationService::updateCurrentPosition(size_t newIndex)
    {
        if (newIndex < history.getCount())
        {
            currentIndex = newIndex;
        }
        else if (!history.isEmpty())
        {
            currentIndex = history.getCount() - 1;
        }
        else
        {
            currentIndex = 0;
            hasValidHistory = false;
        }
    }

    void NavigationService::discardForwardHistory()
    {
        if (hasValidHistory && currentIndex < history.getCount() - 1)
        {
            history.removeRange(history.begin() + currentIndex + 1, history.end());
        }
    }

    size_t NavigationService::findEntryIndex(String const& viewId) const
    {
        for (size_t i = 0; i < history.getCount(); ++i)
        {
            if (history[i].viewId == viewId)
            {
                return i;
            }
        }
        return static_cast<size_t>(-1);  // Not found
    }

    void NavigationService::removeEntry(String const& viewId)
    {
        if (history.isEmpty())
        {
            return;
        }

        size_t originalCurrentIndex = currentIndex;
        size_t removedBeforeOrAtCurrent = 0;

        for (size_t i = 0; i < history.getCount(); ++i)
        {
            if (history[i].viewId == viewId && i <= originalCurrentIndex)
            {
                ++removedBeforeOrAtCurrent;
            }
        }

        auto iter = std::remove_if(history.begin(), history.end(), [&viewId](NavigationEntry const& entry)
                                   {
                                       return entry.viewId == viewId;
                                   });

        if (iter == history.end())
        {
            return;
        }

        history.removeRange(iter, history.end());

        if (history.isEmpty())
        {
            currentIndex = 0;
            hasValidHistory = false;
            return;
        }

        if (removedBeforeOrAtCurrent > 0)
        {
            if (originalCurrentIndex >= removedBeforeOrAtCurrent)
            {
                currentIndex = originalCurrentIndex - removedBeforeOrAtCurrent;
            }
            else
            {
                currentIndex = 0;
            }
        }

        if (currentIndex >= history.getCount())
        {
            currentIndex = history.getCount() - 1;
        }

        hasValidHistory = true;
    }

    void NavigationService::clear()
    {
        history.removeAll();
        currentIndex = 0;
        hasValidHistory = false;
    }

    NavigationEntry const* NavigationService::getCurrentEntry() const
    {
        if (hasValidHistory && currentIndex < history.getCount())
        {
            return &history[currentIndex];
        }
        return nullptr;
    }

}
