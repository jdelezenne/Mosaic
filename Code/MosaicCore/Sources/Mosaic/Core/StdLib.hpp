#pragma once

#include <cstddef>
#include <cstdint>

namespace std
{
    class exception;
    class runtime_error;
    class logic_error;
    class invalid_argument;
    class out_of_range;

    template <typename Ep>
    class initializer_list;

    inline namespace __1
    {
        template <typename T>
        class allocator;

        template <typename CharT>
        struct char_traits;

        template <typename T>
        struct less;

        template <typename T>
        struct hash;

        template <typename T>
        struct equal_to;

        template <typename T, typename Allocator>
        class deque;

        template <intmax_t _Num, intmax_t _Den>
        class ratio;

        template <typename T1, typename T2>
        struct pair;

        template <typename CharT, typename Traits, typename Allocator>
        class basic_string;

        template <typename T, typename Allocator>
        class vector;

        template <typename Key, typename T, typename Compare, typename Allocator>
        class map;

        template <typename Key, typename T, typename Hash, typename KeyEqual, typename Allocator>
        class unordered_map;

        template <typename Key, typename Compare, typename Allocator>
        class set;

        template <typename Key, typename Hash, typename KeyEqual, typename Allocator>
        class unordered_set;

        template <typename T, typename Container>
        class queue;

        template <typename T, typename Container, typename Compare>
        class priority_queue;

        template <typename T, typename D>
        class unique_ptr;

        template <typename T>
        class shared_ptr;

        template <typename T>
        class weak_ptr;

        template <typename Signature>
        class function;

        template <typename T>
        class optional;

        template <typename... Types>
        class variant;

        template <typename... Types>
        class tuple;

        class thread;

        class mutex;

        template <typename Mutex>
        class lock_guard;

        template <typename Mutex>
        class unique_lock;

        template <typename T>
        class future;

        template <typename T>
        class promise;

        template <typename CharT, typename Traits, typename Allocator>
        class basic_stringstream;

        template <typename CharT, typename Traits, typename Allocator>
        class basic_ostringstream;

        template <typename CharT, typename Traits, typename Allocator>
        class basic_istringstream;

        inline namespace __fs
        {
            namespace filesystem
            {
                class path;
            }
        }
    }
}
