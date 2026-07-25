#pragma once

/// @file Foundation.hpp
/// Ark is the type foundation. Mosaic exposes short names only as migration usings.
/// Prefer `Ark::String`, `Ark::StringSlice`, `Ark::Collections::Array`, `Ark::Option`,
/// and `Ark::Result` at new call sites; these usings exist so existing Mosaic:: code compiles.

#include "Ark/Collections/Array.hpp"
#include "Ark/Core/Option.hpp"
#include "Ark/Core/Result.hpp"
#include "Ark/Strings/Format.hpp"
#include "Ark/Strings/String.hpp"
#include "Ark/Strings/StringSlice.hpp"

#include "Mosaic/Core/Types.hpp"

#include <utility>

namespace Mosaic
{
    using String = Ark::String;
    using StringView = Ark::StringSlice;
    using Ark::format;

    template <typename T>
    using Vector = Ark::Collections::Array<T>;

    template <typename T>
    using Optional = Ark::Option<T>;

    using NilOption = Ark::NoneOption;
    inline constexpr NilOption nilOption = Ark::none;

    using Ark::makeOption;

    template <typename T, typename... Args>
    inline Optional<T> makeOptional(Args&&... args)
    {
        return Ark::makeOption<T>(std::forward<Args>(args)...);
    }

    template <typename E>
    using Error = Ark::Error<E>;

    inline constexpr Ark::UnexpectedResultTag unexpectedResult = Ark::unexpectedResult;

    template <typename T, typename E>
    using Result = Ark::Result<T, E>;

    template <typename E>
    using ErrorResult = Ark::Result<Ark::Void, E>;

    using Ark::makeError;
    using Ark::makeResult;

    template <typename E>
    inline ErrorResult<E> makeSuccess()
    {
        return Ark::makeResult<E>();
    }

    inline Error<String> makeError(char const* message)
    {
        return Error<String>(String(message));
    }

    template <typename T>
    inline Result<T, String> makeError(char const* message)
    {
        return Result<T, String>(unexpectedResult, String(message));
    }

    template <typename T>
    inline Result<T, String> makeError(String message)
    {
        return Result<T, String>(unexpectedResult, std::move(message));
    }

    template <typename T, typename E>
    inline Result<T, E> makeError(E message)
    {
        return Result<T, E>(unexpectedResult, std::move(message));
    }

    template <typename T, typename E>
    inline void swap(Result<T, E>& a, Result<T, E>& b)
    {
        a.swap(b);
    }
}
