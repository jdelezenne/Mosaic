#pragma once

#include "Mosaic/Core/Optional.hpp"
#include "Mosaic/Core/StdLib.hpp"

#include <cstddef>
#include <cstdint>

namespace Mosaic
{
    // Integer types
    using int8 = std::int8_t;
    using uint8 = std::uint8_t;
    using int16 = std::int16_t;
    using uint16 = std::uint16_t;
    using int32 = std::int32_t;
    using uint32 = std::uint32_t;
    using int64 = std::int64_t;
    using uint64 = std::uint64_t;

    // Size types
    using usize = std::size_t;
    using isize = std::ptrdiff_t;
    using intptr = std::intptr_t;
    using uintptr = std::uintptr_t;

    using byte = uint8;

    template <typename Ep>
    using InitializerList = std::initializer_list<Ep>;

    template <typename... Types>
    using Variant = std::variant<Types...>;

    template <typename First, typename Second>
    using Pair = std::pair<First, Second>;

    template <typename... Types>
    using Tuple = std::tuple<Types...>;

    using Thread = std::thread;
    using Mutex = std::mutex;

    template <typename MutexType>
    using LockGuard = std::lock_guard<MutexType>;

    template <typename MutexType>
    using UniqueLock = std::unique_lock<MutexType>;

    template <typename T>
    using Future = std::future<T>;

    template <typename T>
    using Promise = std::promise<T>;

    using Exception = std::exception;
    using RuntimeError = std::runtime_error;
    using LogicError = std::logic_error;
    using InvalidArgument = std::invalid_argument;
    using OutOfRange = std::out_of_range;
}
