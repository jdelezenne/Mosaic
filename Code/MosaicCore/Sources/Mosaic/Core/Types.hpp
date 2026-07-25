#pragma once

#include "Ark/Core/Types.hpp"

#include "Mosaic/Core/StdLib.hpp"

#include <exception>
#include <future>
#include <initializer_list>
#include <mutex>
#include <stdexcept>
#include <thread>
#include <tuple>
#include <utility>
#include <variant>

namespace Mosaic
{
    using Ark::int16;
    using Ark::int32;
    using Ark::int64;
    using Ark::int8;
    using Ark::uint16;
    using Ark::uint32;
    using Ark::uint64;
    using Ark::uint8;

    using Ark::intptr;
    using Ark::isize;
    using Ark::uintptr;
    using Ark::usize;

    using byte = uint8;

    template <typename Ep>
    using InitializerList = std::initializer_list<Ep>;

    template <typename First, typename Second>
    using Pair = std::pair<First, Second>;

    template <typename... Types>
    using Variant = std::variant<Types...>;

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
