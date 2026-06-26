#pragma once

#include "Mosaic/Core/Common.hpp"
#include "Mosaic/Core/Types.hpp"

#include <initializer_list>
#include <map>
#include <type_traits>
#include <utility>

namespace Mosaic
{
    template <typename Key, typename T, typename Compare = std::less<Key>>
    struct SortedMap final
    {
    private:
        std::map<Key, T, Compare> storage;

    public:
        using key_type = Key;
        using mapped_type = T;
        using value_type = typename std::map<Key, T, Compare>::value_type;
        using size_type = typename std::map<Key, T, Compare>::size_type;
        using difference_type = typename std::map<Key, T, Compare>::difference_type;
        using key_compare = Compare;
        using value_compare = typename std::map<Key, T, Compare>::value_compare;
        using reference = typename std::map<Key, T, Compare>::reference;
        using const_reference = typename std::map<Key, T, Compare>::const_reference;
        using pointer = typename std::map<Key, T, Compare>::pointer;
        using const_pointer = typename std::map<Key, T, Compare>::const_pointer;
        using iterator = typename std::map<Key, T, Compare>::iterator;
        using const_iterator = typename std::map<Key, T, Compare>::const_iterator;
        using reverse_iterator = typename std::map<Key, T, Compare>::reverse_iterator;
        using const_reverse_iterator = typename std::map<Key, T, Compare>::const_reverse_iterator;

        MOSAIC_DEFAULT_COPYABLE_MOVABLE(SortedMap);

        explicit SortedMap(key_compare const& comp)
            : storage(comp)
        {
        }

        template <typename InputIter, typename = std::enable_if_t<!std::is_integral_v<InputIter>>>
        SortedMap(InputIter first, InputIter last, key_compare const& comp = key_compare())
            : storage(first, last, comp)
        {
        }

        SortedMap(std::initializer_list<value_type> init, key_compare const& comp = key_compare())
            : storage(init, comp)
        {
        }

        bool isEmpty() const
        {
            return storage.empty();
        }

        size_type getCount() const
        {
            return storage.size();
        }

        void removeAll()
        {
            storage.clear();
        }


        bool contains(Key const& key) const
        {
            return storage.find(key) != storage.end();
        }

        mapped_type& getAt(Key const& key)
        {
            return storage.at(key);
        }

        mapped_type const& getAt(Key const& key) const
        {
            return storage.at(key);
        }

        mapped_type& operator[](Key const& key)
        {
            return storage[key];
        }

        mapped_type& operator[](Key&& key)
        {
            return storage[std::move(key)];
        }

        template <typename K>
        iterator find(K const& key)
        {
            return storage.find(key);
        }

        template <typename K>
        const_iterator find(K const& key) const
        {
            return storage.find(key);
        }

        Pair<iterator, bool> insert(value_type const& value)
        {
            return storage.insert(value);
        }

        Pair<iterator, bool> insert(value_type&& value)
        {
            return storage.insert(std::move(value));
        }

        iterator insert(const_iterator hint, value_type const& value)
        {
            return storage.insert(hint, value);
        }

        iterator insert(const_iterator hint, value_type&& value)
        {
            return storage.insert(hint, std::move(value));
        }

        template <typename InputIt>
        void insert(InputIt first, InputIt last)
        {
            storage.insert(first, last);
        }

        void insert(std::initializer_list<value_type> ilist)
        {
            storage.insert(ilist);
        }

        template <typename... Args>
        Pair<iterator, bool> emplace(Args&&... args)
        {
            return storage.emplace(std::forward<Args>(args)...);
        }

        template <typename... Args>
        Pair<iterator, bool> tryEmplace(Key const& key, Args&&... args)
        {
            return storage.try_emplace(key, std::forward<Args>(args)...);
        }

        template <typename... Args>
        Pair<iterator, bool> tryEmplace(Key&& key, Args&&... args)
        {
            return storage.try_emplace(std::move(key), std::forward<Args>(args)...);
        }

        template <typename M>
        Pair<iterator, bool> insertOrAssign(Key const& key, M&& obj)
        {
            return storage.insert_or_assign(key, std::forward<M>(obj));
        }

        template <typename M>
        Pair<iterator, bool> insertOrAssign(Key&& key, M&& obj)
        {
            return storage.insert_or_assign(std::move(key), std::forward<M>(obj));
        }

        size_type remove(Key const& key)
        {
            return storage.erase(key);
        }

        iterator remove(iterator pos)
        {
            return storage.erase(pos);
        }

        iterator remove(const_iterator pos)
        {
            return storage.erase(pos);
        }

        Pair<iterator, iterator> getEqualRange(key_type const& key)
        {
            auto [first, last] = storage.equal_range(key);
            return {first, last};
        }

        Pair<const_iterator, const_iterator> getEqualRange(key_type const& key) const
        {
            auto [first, last] = storage.equal_range(key);
            return {first, last};
        }

        void mergeWith(SortedMap& other)
        {
            storage.merge(other.storage);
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

        std::map<Key, T, Compare>& stdMap()
        {
            return storage;
        }

        std::map<Key, T, Compare> const& stdMap() const
        {
            return storage;
        }

        SortedMap& operator=(std::map<Key, T, Compare> const& other)
        {
            storage = other;
            return *this;
        }

        SortedMap& operator=(std::map<Key, T, Compare>&& other)
        {
            storage = std::move(other);
            return *this;
        }
    };

    template <typename Key, typename T, typename Compare>
    inline void swap(SortedMap<Key, T, Compare>& a, SortedMap<Key, T, Compare>& b)
    {
        a.stdMap().swap(b.stdMap());
    }
}
