#pragma once

#include "Mosaic/Core/Common.hpp"
#include <deque>
#include <initializer_list>
#include <type_traits>
#include <utility>

namespace Mosaic
{
    template <typename T>
    struct Deque final
    {
    private:
        std::deque<T> storage;

    public:
        using value_type = T;
        using size_type = typename std::deque<T>::size_type;
        using difference_type = typename std::deque<T>::difference_type;
        using reference = typename std::deque<T>::reference;
        using const_reference = typename std::deque<T>::const_reference;
        using pointer = typename std::deque<T>::pointer;
        using const_pointer = typename std::deque<T>::const_pointer;
        using iterator = typename std::deque<T>::iterator;
        using const_iterator = typename std::deque<T>::const_iterator;
        using reverse_iterator = typename std::deque<T>::reverse_iterator;
        using const_reverse_iterator = typename std::deque<T>::const_reverse_iterator;

        MOSAIC_DEFAULT_COPYABLE_MOVABLE(Deque<T>);

        explicit Deque(size_type count, T const& value = T())
            : storage(count, value)
        {
        }

        template <typename InputIter, typename = std::enable_if_t<!std::is_integral_v<InputIter>>>
        Deque(InputIter first, InputIter last)
            : storage(first, last)
        {
        }

        Deque(std::initializer_list<T> init)
            : storage(init)
        {
        }

        constexpr bool isEmpty() const
        {
            return storage.empty();
        }

        constexpr size_type getCount() const
        {
            return storage.size();
        }

        reference getAt(size_type index)
        {
            return storage.at(index);
        }

        const_reference getAt(size_type index) const
        {
            return storage.at(index);
        }

        void pushFront(T const& value)
        {
            storage.push_front(value);
        }

        void pushFront(T&& value)
        {
            storage.push_front(std::move(value));
        }

        template <typename... Args>
        reference emplaceFront(Args&&... args)
        {
            storage.emplace_front(std::forward<Args>(args)...);
            return storage.front();
        }

        void popFront()
        {
            storage.pop_front();
        }

        void pushBack(T const& value)
        {
            storage.push_back(value);
        }

        void pushBack(T&& value)
        {
            storage.push_back(std::move(value));
        }

        void append(T const& value)
        {
            pushBack(value);
        }

        void append(T&& value)
        {
            pushBack(std::move(value));
        }

        template <typename... Args>
        reference emplaceBack(Args&&... args)
        {
            return storage.emplace_back(std::forward<Args>(args)...);
        }

        void popBack()
        {
            storage.pop_back();
        }

        void removeAll()
        {
            storage.clear();
        }

        reference front()
        {
            return storage.front();
        }

        const_reference front() const
        {
            return storage.front();
        }

        reference back()
        {
            return storage.back();
        }

        const_reference back() const
        {
            return storage.back();
        }

        iterator begin()
        {
            return storage.begin();
        }

        const_iterator begin() const
        {
            return storage.begin();
        }

        const_iterator cbegin() const
        {
            return storage.cbegin();
        }

        iterator end()
        {
            return storage.end();
        }

        const_iterator end() const
        {
            return storage.end();
        }

        const_iterator cend() const
        {
            return storage.cend();
        }

        reverse_iterator rbegin()
        {
            return storage.rbegin();
        }

        const_reverse_iterator rbegin() const
        {
            return storage.rbegin();
        }

        const_reverse_iterator crbegin() const
        {
            return storage.crbegin();
        }

        reverse_iterator rend()
        {
            return storage.rend();
        }

        const_reverse_iterator rend() const
        {
            return storage.rend();
        }

        const_reverse_iterator crend() const
        {
            return storage.crend();
        }

        std::deque<T>& stdDeque()
        {
            return storage;
        }

        std::deque<T> const& stdDeque() const
        {
            return storage;
        }

        reference operator[](size_type i)
        {
            return storage[i];
        }

        const_reference operator[](size_type i) const
        {
            return storage[i];
        }
    };

    template <typename T>
    inline void swap(Deque<T>& a, Deque<T>& b)
    {
        a.stdDeque().swap(b.stdDeque());
    }
}


