#pragma once

#include "Mosaic/Core/Common.hpp"
#include "Mosaic/Core/Types.hpp"

#include <initializer_list>
#include <set>
#include <type_traits>
#include <utility>

namespace Mosaic
{
    template <typename Key, typename Compare = std::less<Key>>
    struct SortedSet final
    {
    private:
        std::set<Key, Compare> storage;

    public:
        using key_type = Key;
        using value_type = typename std::set<Key, Compare>::value_type;
        using size_type = typename std::set<Key, Compare>::size_type;
        using difference_type = typename std::set<Key, Compare>::difference_type;
        using key_compare = Compare;
        using value_compare = typename std::set<Key, Compare>::value_compare;
        using reference = typename std::set<Key, Compare>::reference;
        using const_reference = typename std::set<Key, Compare>::const_reference;
        using pointer = typename std::set<Key, Compare>::pointer;
        using const_pointer = typename std::set<Key, Compare>::const_pointer;
        using iterator = typename std::set<Key, Compare>::iterator;
        using const_iterator = typename std::set<Key, Compare>::const_iterator;
        using reverse_iterator = typename std::set<Key, Compare>::reverse_iterator;
        using const_reverse_iterator = typename std::set<Key, Compare>::const_reverse_iterator;

        MOSAIC_DEFAULT_COPYABLE_MOVABLE(SortedSet);

        explicit SortedSet(key_compare const& comp)
            : storage(comp)
        {
        }

        template <typename InputIter, typename = std::enable_if_t<!std::is_integral_v<InputIter>>>
        SortedSet(InputIter first, InputIter last, key_compare const& comp = key_compare())
            : storage(first, last, comp)
        {
        }

        SortedSet(std::initializer_list<value_type> init, key_compare const& comp = key_compare())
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

        key_compare getKeyComparer() const
        {
            return storage.key_comp();
        }

        value_compare getValueComparer() const
        {
            return storage.value_comp();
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

        size_type remove(Key const& key)
        {
            return storage.erase(key);
        }

        iterator remove(const_iterator pos)
        {
            return storage.erase(pos);
        }

        bool contains(Key const& key)
        {
            return storage.find(key) != storage.end();
        }

        iterator find(Key const& key)
        {
            return storage.find(key);
        }

        const_iterator find(Key const& key) const
        {
            return storage.find(key);
        }

        size_type getCount(Key const& key) const
        {
            return storage.count(key);
        }

        Pair<iterator, iterator> equalRange(key_type const& key)
        {
            auto range = storage.equal_range(key);
            return {range.first, range.second};
        }

        Pair<const_iterator, const_iterator> equalRange(key_type const& key) const
        {
            auto range = storage.equal_range(key);
            return {range.first, range.second};
        }

        iterator getLowerBound(key_type const& key)
        {
            return storage.lower_bound(key);
        }

        const_iterator getLowerBound(key_type const& key) const
        {
            return storage.lower_bound(key);
        }

        iterator getUpperBound(key_type const& key)
        {
            return storage.upper_bound(key);
        }

        const_iterator getUpperBound(key_type const& key) const
        {
            return storage.upper_bound(key);
        }

        void mergeWith(SortedSet& other)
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

        std::set<Key, Compare>& stdSet()
        {
            return storage;
        }

        std::set<Key, Compare> const& stdSet() const
        {
            return storage;
        }
    };

    template <typename Key, typename Compare>
    inline void swap(SortedSet<Key, Compare>& a, SortedSet<Key, Compare>& b)
    {
        a.stdSet().swap(b.stdSet());
    }
}
