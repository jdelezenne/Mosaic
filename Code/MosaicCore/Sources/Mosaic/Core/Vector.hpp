#pragma once

#include "Mosaic/Core/Common.hpp"
#include "Mosaic/Core/Types.hpp"

#include <algorithm>
#include <initializer_list>
#include <iterator>
#include <type_traits>
#include <utility>
#include <vector>

namespace Mosaic
{
    template <typename T>
    struct Vector final
    {
    private:
        std::vector<T> storage;

    public:
        using value_type = T;
        using size_type = typename std::vector<T>::size_type;
        using difference_type = typename std::vector<T>::difference_type;
        using reference = typename std::vector<T>::reference;
        using const_reference = typename std::vector<T>::const_reference;
        using pointer = typename std::vector<T>::pointer;
        using const_pointer = typename std::vector<T>::const_pointer;
        using iterator = typename std::vector<T>::iterator;
        using const_iterator = typename std::vector<T>::const_iterator;
        using reverse_iterator = typename std::vector<T>::reverse_iterator;
        using const_reverse_iterator = typename std::vector<T>::const_reverse_iterator;

        static constexpr size_type noPosition = static_cast<size_type>(-1);

        MOSAIC_DEFAULT_COPYABLE_MOVABLE(Vector<T>);

        explicit Vector(size_type count, T const& value = T())
            : storage(count, value)
        {
        }

        template <typename InputIter, typename = std::enable_if_t<!std::is_integral_v<InputIter>>>
        Vector(InputIter first, InputIter last)
            : storage(first, last)
        {
        }

        Vector(std::initializer_list<T> init)
            : storage(init)
        {
        }

        std::vector<T>& stdVector()
        {
            return storage;
        }

        std::vector<T> const& stdVector() const
        {
            return storage;
        }

        constexpr bool isEmpty() const
        {
            return storage.empty();
        }

        constexpr size_type getCount() const
        {
            return storage.size();
        }

        constexpr size_type getCapacity() const
        {
            return storage.capacity();
        }

        void reserve(size_type newCap)
        {
            storage.reserve(newCap);
        }

        void shrinkToFit()
        {
            storage.shrink_to_fit();
        }

        reference getAt(size_type index)
        {
            return storage.at(index);
        }

        constexpr const_reference getAt(size_type index) const
        {
            return storage.at(index);
        }

        constexpr T const* asPointer() const
        {
            return storage.data();
        }

        T* asMutablePointer()
        {
            return storage.data();
        }

        void pushLast(T const& value)
        {
            storage.push_back(value);
        }

        void pushLast(T&& value)
        {
            storage.push_back(std::move(value));
        }

        void pushBack(T const& value)
        {
            storage.push_back(value);
        }

        void pushBack(T&& value)
        {
            storage.push_back(std::move(value));
        }

        void pushBack(std::initializer_list<T> list)
        {
            storage.insert(storage.end(), list);
        }

        template <typename... Args>
        reference emplaceLast(Args&&... args)
        {
            return storage.emplace_back(std::forward<Args>(args)...);
        }

        void popLast()
        {
            storage.pop_back();
        }

        iterator insert(const_iterator pos, T const& value)
        {
            return storage.insert(pos, value);
        }

        iterator insert(const_iterator pos, T&& value)
        {
            return storage.insert(pos, std::move(value));
        }

        iterator insert(const_iterator pos, std::initializer_list<T> list)
        {
            return storage.insert(pos, list);
        }

        constexpr void append(T const& value)
        {
            storage.push_back(value);
        }

        constexpr void append(T&& value)
        {
            storage.push_back(std::move(value));
        }

        template <typename InputIt>
        void append(InputIt first, InputIt last)
        {
            storage.insert(storage.end(), first, last);
        }

        template <typename InputIt>
        iterator insert(const_iterator pos, InputIt first, InputIt last)
        {
            return storage.insert(pos, first, last);
        }

        constexpr iterator removeAt(const_iterator pos)
        {
            return storage.erase(pos);
        }

        iterator removeRange(const_iterator first, const_iterator last)
        {
            return storage.erase(first, last);
        }

        void removeAll()
        {
            storage.clear();
        }

        void resize(size_type count)
        {
            storage.resize(count);
        }

        void resize(size_type count, T const& value)
        {
            storage.resize(count, value);
        }

        void replaceAll(size_type count, T const& value)
        {
            storage.assign(count, value);
        }

        template <typename InputIt>
        void replaceAll(InputIt first, InputIt last)
        {
            storage.assign(first, last);
        }

        void replaceAll(std::initializer_list<T> list)
        {
            storage.assign(list);
        }

        void swap(Vector& other)
        {
            storage.swap(other.storage);
        }

        bool contains(T const& value) const
        {
            return std::find(storage.begin(), storage.end(), value) != storage.end();
        }

        size_type findFirst(T const& value, size_type pos = 0) const
        {
            if (pos > storage.size())
            {
                return noPosition;
            }
            for (size_type i = pos; i < storage.size(); ++i)
            {
                if (storage[i] == value)
                {
                    return i;
                }
            }
            return noPosition;
        }

        size_type findLast(T const& value) const
        {
            if (storage.empty())
            {
                return noPosition;
            }
            for (size_type i = storage.size(); i > 0; --i)
            {
                size_type const idx = i - 1;
                if (storage[idx] == value)
                {
                    return idx;
                }
            }
            return noPosition;
        }

        template <typename Predicate>
        Optional<size_type> firstWhere(Predicate predicate, size_type pos = 0) const
        {
            if (pos > storage.size())
            {
                return {};
            }
            auto it = std::find_if(storage.begin() + static_cast<difference_type>(pos), storage.end(), predicate);
            if (it == storage.end())
            {
                return {};
            }
            return static_cast<size_type>(std::distance(storage.begin(), it));
        }

        template <typename Predicate>
        Optional<size_type> lastWhere(Predicate predicate) const
        {
            for (size_type i = storage.size(); i > 0; --i)
            {
                size_type const idx = i - 1;
                if (predicate(storage[idx]))
                {
                    return idx;
                }
            }
            return {};
        }

        Optional<size_type> firstIndexOf(T const& value, size_type pos = 0) const
        {
            size_type const idx = findFirst(value, pos);
            return (idx == noPosition) ? Optional<size_type>() : Optional<size_type>(idx);
        }

        Optional<size_type> lastIndexOf(T const& value) const
        {
            size_type const idx = findLast(value);
            return (idx == noPosition) ? Optional<size_type>() : Optional<size_type>(idx);
        }

#pragma region StdCompatibility
        reference operator[](size_type i)
        {
            return storage[i];
        }

        const_reference operator[](size_type i) const
        {
            return storage[i];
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

        reverse_iterator rend()
        {
            return storage.rend();
        }

        const_reverse_iterator rend() const
        {
            return storage.rend();
        }

        const_reverse_iterator crbegin() const
        {
            return storage.crbegin();
        }

        const_reverse_iterator crend() const
        {
            return storage.crend();
        }
#pragma endregion

        template <typename Predicate>
        usize removeIf(Predicate predicate)
        {
            auto firstToRemove = std::remove_if(storage.begin(), storage.end(), predicate);
            usize const removed = static_cast<usize>(std::distance(firstToRemove, storage.end()));
            storage.erase(firstToRemove, storage.end());
            return removed;
        }
    };

    template <typename T>
    void swap(Vector<T>& a, Vector<T>& b)
    {
        a.stdVector().swap(b.stdVector());
    }
}
