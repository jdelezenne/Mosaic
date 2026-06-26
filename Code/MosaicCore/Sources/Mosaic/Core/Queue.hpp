#pragma once

#include "Mosaic/Core/Common.hpp"
#include <queue>
#include <utility>

namespace Mosaic
{
    template <typename T>
    struct Queue final
    {
    private:
        std::queue<T> storage;

    public:
        using value_type = T;
        using size_type = typename std::queue<T>::size_type;

        MOSAIC_DEFAULT_COPYABLE_MOVABLE(Queue<T>);

        bool isEmpty() const
        {
            return storage.empty();
        }

        size_type getCount() const
        {
            return storage.size();
        }

        void push(T const& value)
        {
            storage.push(value);
        }

        void push(T&& value)
        {
            storage.push(std::move(value));
        }

        template <typename... Args>
        void emplace(Args&&... args)
        {
            storage.emplace(std::forward<Args>(args)...);
        }

        void pop()
        {
            storage.pop();
        }

        value_type& front()
        {
            return storage.front();
        }

        value_type const& front() const
        {
            return storage.front();
        }

        value_type& back()
        {
            return storage.back();
        }

        value_type const& back() const
        {
            return storage.back();
        }

        std::queue<T>& stdQueue()
        {
            return storage;
        }

        std::queue<T> const& stdQueue() const
        {
            return storage;
        }
    };

    template <typename T>
    inline void swap(Queue<T>& a, Queue<T>& b)
    {
        // std::queue has no swap member taking another std::queue by non-const ref in all libcs,
        // so swap via std::swap on underlying container when available.
        std::swap(a.stdQueue(), b.stdQueue());
    }
}


