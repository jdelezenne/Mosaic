#pragma once

#include "Mosaic/Core/Common.hpp"
#include "Mosaic/Core/Types.hpp"

#include <initializer_list>
#include <type_traits>
#include <unordered_map>
#include <utility>

namespace Mosaic
{
    template <typename Key, typename T, typename Hash = std::hash<Key>, typename KeyEqual = std::equal_to<Key>, typename Allocator = std::allocator<std::pair<const Key, T>>>
    struct HashMap final
    {
    private:
        std::unordered_map<Key, T, Hash, KeyEqual, Allocator> storage;

    public:
        using key_type = Key;
        using mapped_type = T;
        using value_type = typename std::unordered_map<Key, T, Hash, KeyEqual, Allocator>::value_type;
        using size_type = typename std::unordered_map<Key, T, Hash, KeyEqual, Allocator>::size_type;
        using difference_type = typename std::unordered_map<Key, T, Hash, KeyEqual, Allocator>::difference_type;
        using hasher = Hash;
        using key_equal = KeyEqual;
        using allocator_type = Allocator;
        using reference = typename std::unordered_map<Key, T, Hash, KeyEqual, Allocator>::reference;
        using const_reference = typename std::unordered_map<Key, T, Hash, KeyEqual, Allocator>::const_reference;
        using pointer = typename std::unordered_map<Key, T, Hash, KeyEqual, Allocator>::pointer;
        using const_pointer = typename std::unordered_map<Key, T, Hash, KeyEqual, Allocator>::const_pointer;
        using iterator = typename std::unordered_map<Key, T, Hash, KeyEqual, Allocator>::iterator;
        using const_iterator = typename std::unordered_map<Key, T, Hash, KeyEqual, Allocator>::const_iterator;
        using local_iterator = typename std::unordered_map<Key, T, Hash, KeyEqual, Allocator>::local_iterator;
        using const_local_iterator = typename std::unordered_map<Key, T, Hash, KeyEqual, Allocator>::const_local_iterator;

        MOSAIC_DEFAULT_COPYABLE_MOVABLE(HashMap);

        explicit HashMap(size_type bucketCount)
            : storage(bucketCount)
        {
        }

        HashMap(size_type bucketCount, Hash const& hash, KeyEqual const& equal, Allocator const& alloc)
            : storage(bucketCount, hash, equal, alloc)
        {
        }

        template <typename InputIter, typename = std::enable_if_t<!std::is_integral_v<InputIter>>>
        HashMap(InputIter first, InputIter last)
            : storage(first, last)
        {
        }

        template <typename InputIter, typename = std::enable_if_t<!std::is_integral_v<InputIter>>, typename Dummy = void>
        HashMap(InputIter first, InputIter last, size_type bucketCount)
            : storage(first, last, bucketCount)
        {
            (void)sizeof(Dummy);
        }

        HashMap(std::initializer_list<value_type> init)
            : storage(init)
        {
        }

        HashMap(std::initializer_list<value_type> init, size_type bucketCount)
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

        size_type getCount(Key const& key) const
        {
            return storage.count(key);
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

        mapped_type& getOrDefault(Key const& key, mapped_type& defaultValue = {})
        {
            auto iter = storage.find(key);
            return iter != storage.end() ? iter->second : defaultValue;
        }

        mapped_type const& getOrDefault(Key const& key, mapped_type const& defaultValue = {}) const
        {
            auto iter = storage.find(key);
            return iter != storage.end() ? iter->second : defaultValue;
        }

        iterator find(Key const& key)
        {
            return storage.find(key);
        }

        const_iterator find(Key const& key) const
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

        Pair<iterator, iterator> equalRange(key_type const& key)
        {
            auto [first, last] = storage.equal_range(key);
            return {first, last};
        }

        Pair<const_iterator, const_iterator> equalRange(key_type const& key) const
        {
            auto [first, last] = storage.equal_range(key);
            return {first, last};
        }

        // Bucket interface
        

        size_type getBucket(key_type const& key) const
        {
            return storage.bucket(key);
        }

        size_type getBucketSize(size_type n) const
        {
            return storage.bucket_size(n);
        }

        void mergeWith(HashMap& other)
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

        std::unordered_map<Key, T, Hash, KeyEqual, Allocator>& stdUnorderedMap()
        {
            return storage;
        }

        std::unordered_map<Key, T, Hash, KeyEqual, Allocator> const& stdUnorderedMap() const
        {
            return storage;
        }

        mapped_type& operator[](Key const& key)
        {
            return storage[key];
        }

        mapped_type& operator[](Key&& key)
        {
            return storage[std::move(key)];
        }
    };

    template <typename Key, typename T, typename Hash, typename KeyEqual, typename Allocator>
    inline void swap(HashMap<Key, T, Hash, KeyEqual, Allocator>& a, HashMap<Key, T, Hash, KeyEqual, Allocator>& b)
    {
        a.stdUnorderedMap().swap(b.stdUnorderedMap());
    }
}
