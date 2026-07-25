#pragma once

#include "Mosaic/Core/Foundation.hpp"

#include "Mosaic/Core/Types.hpp"

#include <algorithm>
#include <functional>
#include <iterator>
#include <tuple>
#include <type_traits>
#include <utility>

namespace Mosaic
{
    template <typename T, usize N>
    struct Array final
    {
        using value_type = T;
        using size_type = usize;
        using difference_type = isize;
        using reference = T&;
        using const_reference = T const&;
        using pointer = T*;
        using const_pointer = T const*;
        using iterator = T*;
        using const_iterator = T const*;
        using reverse_iterator = std::reverse_iterator<iterator>;
        using const_reverse_iterator = std::reverse_iterator<const_iterator>;

        T storage[N];

#pragma region Utilities

        constexpr bool isEmpty() const
        {
            return N == 0;
        }

        constexpr size_type getCount() const
        {
            return static_cast<size_type>(N);
        }

        constexpr size_type getCapacity() const
        {
            return static_cast<size_type>(N);
        }

        constexpr T const* asPointer() const
        {
            return storage;
        }

        T* asMutablePointer()
        {
            return storage;
        }

        void swapWith(Array& other)
        {
            using std::swap;

            for (usize i = 0; i < N; ++i)
            {
                std::swap(storage[i], other.storage[i]);
            }
        }

        void fillWith(T const& value)
        {
            for (usize i = 0; i < N; ++i)
            {
                storage[i] = value;
            }
        }

#pragma endregion

#pragma region Accessing Elements

        reference getAt(size_type index)
        {
            return storage[index];
        }

        constexpr const_reference getAt(size_type index) const
        {
            return storage[index];
        }

        Optional<std::reference_wrapper<T>> tryGetAt(size_type index)
        {
            if (index < static_cast<size_type>(N))
            {
                return Optional<std::reference_wrapper<T>>{std::ref(storage[index])};
            }

            return Optional<std::reference_wrapper<T>>{};
        }

        Optional<std::reference_wrapper<T const>> tryGetAt(size_type index) const
        {
            if (index < static_cast<size_type>(N))
            {
                return Optional<std::reference_wrapper<T const>>{std::cref(storage[index])};
            }

            return Optional<std::reference_wrapper<T const>>{};
        }

        reference getFirst()
        {
            return storage[0];
        }

        constexpr const_reference getFirst() const
        {
            return storage[0];
        }

        reference getLast()
        {
            return storage[N - 1];
        }

        constexpr const_reference getLast() const
        {
            return storage[N - 1];
        }

#pragma endregion

#pragma region Iterating Elements

        constexpr iterator getStart()
        {
            return storage;
        }

        constexpr const_iterator getStart() const
        {
            return storage;
        }

        constexpr iterator getEnd()
        {
            return storage + N;
        }

        constexpr const_iterator getEnd() const
        {
            return storage + N;
        }

#pragma endregion

#pragma region Finding Elements

        bool contains(T const& value) const
        {
            for (size_type i = 0; i < static_cast<size_type>(N); ++i)
            {
                if (storage[i] == value)
                {
                    return true;
                }
            }

            return false;
        }

        template <typename Predicate>
        bool containsWhere(Predicate&& predicate) const
        {
            for (size_type i = 0; i < static_cast<size_type>(N); ++i)
            {
                if (predicate(storage[i]))
                {
                    return true;
                }
            }

            return false;
        }

        template <typename Predicate>
        bool allSatisfy(Predicate&& predicate) const
        {
            for (size_type i = 0; i < static_cast<size_type>(N); ++i)
            {
                if (!predicate(storage[i]))
                {
                    return false;
                }
            }

            return true;
        }

        template <typename Predicate>
        Optional<std::reference_wrapper<T>> firstWhere(Predicate&& predicate)
        {
            for (size_type i = 0; i < static_cast<size_type>(N); ++i)
            {
                if (predicate(storage[i]))
                {
                    return Optional<std::reference_wrapper<T>>{std::ref(storage[i])};
                }
            }

            return Optional<std::reference_wrapper<T>>{};
        }

        template <typename Predicate>
        Optional<std::reference_wrapper<T const>> firstWhere(Predicate&& predicate) const
        {
            for (size_type i = 0; i < static_cast<size_type>(N); ++i)
            {
                if (predicate(storage[i]))
                {
                    return Optional<std::reference_wrapper<T const>>{std::cref(storage[i])};
                }
            }

            return Optional<std::reference_wrapper<T const>>{};
        }

        Optional<size_type> firstIndexOf(T const& value) const
        {
            for (size_type i = 0; i < static_cast<size_type>(N); ++i)
            {
                if (storage[i] == value)
                {
                    return Optional<size_type>{i};
                }
            }

            return Optional<size_type>{};
        }

        Optional<size_type> indexOf(T const& value) const
        {
            return firstIndexOf(value);
        }

        template <typename Predicate>
        Optional<size_type> firstIndexWhere(Predicate&& predicate) const
        {
            for (size_type i = 0; i < static_cast<size_type>(N); ++i)
            {
                if (predicate(storage[i]))
                {
                    return Optional<size_type>{i};
                }
            }

            return Optional<size_type>{};
        }

        template <typename Predicate>
        Optional<std::reference_wrapper<T>> lastWhere(Predicate&& predicate)
        {
            for (size_type i = static_cast<size_type>(N); i > 0; --i)
            {
                size_type const index = i - 1;
                if (predicate(storage[index]))
                {
                    return Optional<std::reference_wrapper<T>>{std::ref(storage[index])};
                }
            }

            return Optional<std::reference_wrapper<T>>{};
        }

        template <typename Predicate>
        Optional<std::reference_wrapper<T const>> lastWhere(Predicate&& predicate) const
        {
            for (size_type i = static_cast<size_type>(N); i > 0; --i)
            {
                size_type const index = i - 1;
                if (predicate(storage[index]))
                {
                    return Optional<std::reference_wrapper<T const>>{std::cref(storage[index])};
                }
            }

            return Optional<std::reference_wrapper<T const>>{};
        }

        Optional<size_type> lastIndexOf(T const& value) const
        {
            for (size_type i = static_cast<size_type>(N); i > 0; --i)
            {
                size_type const index = i - 1;
                if (storage[index] == value)
                {
                    return Optional<size_type>{index};
                }
            }

            return Optional<size_type>{};
        }

        template <typename Predicate>
        Optional<size_type> lastIndexWhere(Predicate&& predicate) const
        {
            for (size_type i = static_cast<size_type>(N); i > 0; --i)
            {
                size_type const index = i - 1;
                if (predicate(storage[index]))
                {
                    return Optional<size_type>{index};
                }
            }

            return Optional<size_type>{};
        }

#pragma endregion

#pragma region Standard Library Interface

        constexpr iterator begin()
        {
            return getStart();
        }

        constexpr const_iterator begin() const
        {
            return getStart();
        }

        constexpr const_iterator cbegin() const
        {
            return getStart();
        }

        constexpr iterator end()
        {
            return getEnd();
        }

        constexpr const_iterator end() const
        {
            return getEnd();
        }

        constexpr const_iterator cend() const
        {
            return getEnd();
        }

        constexpr reverse_iterator rbegin()
        {
            return reverse_iterator(end());
        }

        constexpr const_reverse_iterator rbegin() const
        {
            return const_reverse_iterator(end());
        }

        constexpr reverse_iterator rend()
        {
            return reverse_iterator(begin());
        }

        constexpr const_reverse_iterator rend() const
        {
            return const_reverse_iterator(begin());
        }

        constexpr const_reverse_iterator crbegin() const
        {
            return const_reverse_iterator(end());
        }

        constexpr const_reverse_iterator crend() const
        {
            return const_reverse_iterator(begin());
        }

#pragma endregion

#pragma region Operators

        constexpr reference operator[](size_type i)
        {
            return storage[i];
        }

        constexpr const_reference operator[](size_type i) const
        {
            return storage[i];
        }

        friend bool operator==(Array<T, N> const& lhs, Array<T, N> const& rhs)
        {
            return std::equal(lhs.begin(), lhs.end(), rhs.begin());
        }

        friend bool operator!=(Array<T, N> const& lhs, Array<T, N> const& rhs)
        {
            return !(lhs == rhs);
        }

        friend bool operator<(Array<T, N> const& lhs, Array<T, N> const& rhs)
        {
            return std::lexicographical_compare(lhs.begin(), lhs.end(), rhs.begin(), rhs.end());
        }

        friend bool operator>(Array<T, N> const& lhs, Array<T, N> const& rhs)
        {
            return rhs < lhs;
        }

        friend bool operator<=(Array<T, N> const& lhs, Array<T, N> const& rhs)
        {
            return !(rhs < lhs);
        }

        friend bool operator>=(Array<T, N> const& lhs, Array<T, N> const& rhs)
        {
            return !(lhs < rhs);
        }

#pragma endregion
    };

    template <typename T, usize N>
    inline void swap(Array<T, N>& a, Array<T, N>& b)
    {
        a.swapWith(b);
    }

    template <typename T, usize N>
    constexpr Array<T, N> makeArray(T const (&cArray)[N])
    {
        Array<T, N> result = {};

        for (usize i = 0; i < N; ++i)
        {
            result[i] = cArray[i];
        }
        return result;
    }

    template <usize I, typename T, usize N>
    constexpr T& get(Array<T, N>& a)
    {
        return a[I];
    }

    template <usize I, typename T, usize N>
    constexpr T const& get(Array<T, N> const& a)
    {
        return a[I];
    }

    template <usize I, typename T, usize N>
    constexpr T&& get(Array<T, N>&& a)
    {
        return static_cast<T&&>(a[I]);
    }

    template <usize I, typename T, usize N>
    constexpr T const&& get(Array<T, N> const&& a)
    {
        return static_cast<T const&&>(a[I]);
    }
}

namespace std
{
    template <typename T, std::size_t N>
    struct tuple_size<Mosaic::Array<T, N>> : std::integral_constant<std::size_t, N>
    {
    };

    template <std::size_t I, typename T, std::size_t N>
    struct tuple_element<I, Mosaic::Array<T, N>>
    {
        using type = T;
    };

    template <typename T, std::size_t N>
    struct tuple_size<Mosaic::Array<T, N> const> : std::integral_constant<std::size_t, N>
    {
    };

    template <std::size_t I, typename T, std::size_t N>
    struct tuple_element<I, Mosaic::Array<T, N> const>
    {
        using type = T const;
    };
}
