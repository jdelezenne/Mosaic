#pragma once

#include "Mosaic/Core/CallbackManager.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Core/TypeInfo/TypeId.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Services/Service.hpp"

#include <mutex>
#include <optional>

namespace Mosaic
{
    struct SelectionItem final
    {
        TypeId typeId = TypeId::Invalid;
        void* payload = nullptr;
        String viewId;
    };

    using SelectionChangedCallback = std::function<void(Vector<SelectionItem> const&)>;

    class SelectionService final : public Service
    {
    private:
        bool initialized = false;
        bool multiSelectEnabled = true;

        Vector<SelectionItem> currentSelection;

        Delegate<void(Vector<SelectionItem> const&)> selectionChanged;

        mutable std::mutex selectionMutex;

    public:
        SelectionService() = default;
        ~SelectionService() override = default;

        bool initialize() override
        {
            initialized = true;
            return true;
        }

        void finalize() override
        {
            std::lock_guard<std::mutex> lock(selectionMutex);

            currentSelection.removeAll();
            selectionChanged.finalize();
            initialized = false;
        }

        bool isInitialized() const override
        {
            return initialized;
        }

        void setMultiSelectEnabled(bool enabled)
        {
            std::lock_guard<std::mutex> lock(selectionMutex);

            multiSelectEnabled = enabled;
            if (!multiSelectEnabled && currentSelection.getCount() > 1)
            {
                Vector<SelectionItem> next;
                next.append(currentSelection.front());
                currentSelection = next;

                notifyChanged();
            }
        }

        bool isMultiSelectEnabled() const
        {
            return multiSelectEnabled;
        }

        void setSingleSelection(SelectionItem const& item)
        {
            std::lock_guard<std::mutex> lock(selectionMutex);

            Vector<SelectionItem> next;
            next.append(item);
            currentSelection = next;

            notifyChanged();
        }

        void setSelection(Vector<SelectionItem> const& items)
        {
            std::lock_guard<std::mutex> lock(selectionMutex);

            Vector<SelectionItem> next;

            if (!multiSelectEnabled)
            {
                if (!items.isEmpty())
                {
                    next.append(items.front());
                }
            }
            else
            {
                next = items;
            }

            currentSelection = std::move(next);
            notifyChanged();
        }

        void addToSelection(SelectionItem const& item)
        {
            std::lock_guard<std::mutex> lock(selectionMutex);
            Vector<SelectionItem> next;

            if (!multiSelectEnabled)
            {
                next.append(item);
            }
            else
            {
                next = currentSelection;
                next.append(item);
            }

            currentSelection = std::move(next);
            notifyChanged();
        }

        void clearSelection()
        {
            std::lock_guard<std::mutex> lock(selectionMutex);

            if (currentSelection.isEmpty())
            {
                return;
            }

            currentSelection.removeAll();
            notifyChanged();
        }

        Vector<SelectionItem> getSelection() const
        {
            std::lock_guard<std::mutex> lock(selectionMutex);

            return currentSelection;
        }

        Optional<SelectionItem> getPrimarySelection() const
        {
            std::lock_guard<std::mutex> lock(selectionMutex);

            if (currentSelection.isEmpty())
            {
                return nilOption;
            }

            return currentSelection.front();
        }

        CallbackHandle onSelectionChanged(SelectionChangedCallback callback)
        {
            return selectionChanged.add(std::move(callback));
        }

        bool removeCallback(CallbackHandle handle)
        {
            return selectionChanged.remove(handle);
        }

    private:
        void notifyChanged()
        {
            selectionChanged.trigger(currentSelection);
        }
    };
}
