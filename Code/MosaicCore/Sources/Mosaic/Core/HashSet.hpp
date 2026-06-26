#pragma once

#include "Mosaic/Core/Common.hpp"
#include "Mosaic/Core/Types.hpp"

#include <initializer_list>
#include <type_traits>
#include <unordered_set>
#include <utility>

namespace Mosaic
{
    template <typename Key, typename Hash = std::hash<Key>, typename KeyEqual = std::equal_to<Key>, typename Allocator = std::allocator<Key>>
    struct HashSet final
    {
    private:
        std::unordered_set<Key, Hash, KeyEqual, Allocator> storage;

    public:
        using key_type = Key;
        using value_type = typename std::unordered_set<Key, Hash, KeyEqual, Allocator>::value_type;
        using size_type = typename std::unordered_set<Key, Hash, KeyEqual, Allocator>::size_type;
        using difference_type = typename std::unordered_set<Key, Hash, KeyEqual, Allocator>::difference_type;
        using hasher = Hash;
        using key_equal = KeyEqual;
        using allocator_type = Allocator;
        using reference = typename std::unordered_set<Key, Hash, KeyEqual, Allocator>::reference;
        using const_reference = typename std::unordered_set<Key, Hash, KeyEqual, Allocator>::const_reference;
        using pointer = typename std::unordered_set<Key, Hash, KeyEqual, Allocator>::pointer;
        using const_pointer = typename std::unordered_set<Key, Hash, KeyEqual, Allocator>::const_pointer;
        using iterator = typename std::unordered_set<Key, Hash, KeyEqual, Allocator>::iterator;
        using const_iterator = typename std::unordered_set<Key, Hash, KeyEqual, Allocator>::const_iterator;
        using local_iterator = typename std::unordered_set<Key, Hash, KeyEqual, Allocator>::local_iterator;
        using const_local_iterator = typename std::unordered_set<Key, Hash, KeyEqual, Allocator>::const_local_iterator;

        MOSAIC_DEFAULT_COPYABLE_MOVABLE(HashSet);

        explicit HashSet(size_type bucketCount)
            : storage(bucketCount)
        {
        }

        HashSet(size_type bucketCount, Hash const& hash, KeyEqual const& equal, Allocator const& alloc)
            : storage(bucketCount, hash, equal, alloc)
        {
        }

        template <typename InputIter, typename = std::enable_if_t<!std::is_integral_v<InputIter>>>
        HashSet(InputIter first, InputIter last)
            : storage(first, last)
        {
        }

        template <typename InputIter, typename = std::enable_if_t<!std::is_integral_v<InputIter>>, typename Dummy = void>
        HashSet(InputIter first, InputIter last, size_type bucketCount)
            : storage(first, last, bucketCount)
        {
            (void)sizeof(Dummy);
        }

        HashSet(std::initializer_list<value_type> init)
            : storage(init)
        {
        }

        HashSet(std::initializer_list<value_type> init, size_type bucketCount)
            : storage(init, bucketCount)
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


        float getLoadFactor() const
        {
            return storage.load_factor();
        }

        float getMaxLoadFactor() const
        {
            return storage.max_load_factor();
        }

        void setMaxLoadFactor(float ml)
        {
            storage.max_load_factor(ml);
        }

        void reserve(size_type newCap)
        {
            storage.reserve(newCap);
        }

        void rehash(size_type buckets)
        {
            storage.rehash(buckets);
        }

        void removeAll()
        {
            storage.clear();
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

        template <typename InputIter>
        void insert(InputIter first, InputIter last)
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

        bool contains(Key const& key) const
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

        // Bucket interface
        size_type getBucketCount() const
        {
            return storage.bucket_count();
        }

        size_type getBucket(Key const& key) const
        {
            return storage.bucket(key);
        }

        size_type getBucketSize(size_type n) const
        {
            return storage.bucket_size(n);
        }

        void mergeWith(HashSet& other)
        {
            storage.merge(other.storage);
        }

        hasher getHashFunction() const
        {
            return storage.hash_function();
        }

        key_equal getKeyEqual() const
        {
            return storage.key_eq();
        }

        allocator_type getAllocator() const
        {
            return storage.get_allocator();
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

        local_iterator begin(size_type n)
        {
            return storage.begin(n);
        }

        const_local_iterator begin(size_type n) const
        {
            return storage.begin(n);
        }

        const_local_iterator cbegin(size_type n) const
        {
            return storage.cbegin(n);
        }

        local_iterator end(size_type n)
        {
            return storage.end(n);
        }

        const_local_iterator end(size_type n) const
        {
            return storage.end(n);
        }

        const_local_iterator cend(size_type n) const
        {
            return storage.cend(n);
        }

        std::unordered_set<Key, Hash, KeyEqual, Allocator>& stdUnorderedSet()
        {
            return storage;
        }

        std::unordered_set<Key, Hash, KeyEqual, Allocator> const& stdUnorderedSet() const
        {
            return storage;
        }
    };

    template <typename Key, typename Hash, typename KeyEqual, typename Allocator>
    inline void swap(HashSet<Key, Hash, KeyEqual, Allocator>& a, HashSet<Key, Hash, KeyEqual, Allocator>& b)
    {
        a.stdUnorderedSet().swap(b.stdUnorderedSet());
    }
}
