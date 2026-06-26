#pragma once

#include "Mosaic/Core/Common.hpp"
#include "Mosaic/Core/String.hpp"

#include <expected>
#include <type_traits>
#include <utility>

namespace Mosaic
{
    template <typename E>
    struct Error final
    {
        MOSAIC_COPYABLE_MOVABLE_NO_DEFAULT_CTOR(Error);

    private:
        std::unexpected<E> storage;

    public:
        using ErrorType = E;

        explicit Error(E const& error)
            : storage(std::unexpected<E>(error))
        {
        }

        explicit Error(E&& error)
            : storage(std::unexpected<E>(std::move(error)))
        {
        }

        E& getError()
        {
            return storage.error();
        }

        E const& getError() const
        {
            return storage.error();
        }

        std::unexpected<E> stdError() const
        {
            return storage;
        }
    };

    template <typename T, typename E>
    struct Result final
    {
        MOSAIC_DEFAULT_COPYABLE_MOVABLE(Result);

    private:
        std::expected<T, E> storage;

    public:
        using ValueType = T;
        using ErrorType = E;

        explicit Result(std::expected<T, E> expected)
            : storage(std::move(expected))
        {
        }

        Result(T const& value)
            : storage(value)
        {
        }

        Result(T&& value)
            : storage(std::move(value))
        {
        }

        Result(Error<E> error)
            : storage(error.stdError())
        {
        }

        template <typename G, typename = std::enable_if_t<std::is_constructible_v<E, G>>>
        Result(Error<G> error)
            : storage(std::unexpected<E>(E(error.getError())))
        {
        }

        template <typename G, typename = std::enable_if_t<std::is_constructible_v<E, G>>>
        Result(G&& error)
            : storage(std::unexpected<E>(E(std::forward<G>(error))))
        {
        }

        Result& operator=(T const& value)
        {
            storage = std::expected<T, E>(value);
            return *this;
        }

        Result& operator=(T&& value)
        {
            storage = std::expected<T, E>(std::move(value));
            return *this;
        }

        Result& operator=(Error<E> error)
        {
            storage = error.stdError();
            return *this;
        }

        template <typename G, typename = std::enable_if_t<std::is_constructible_v<E, G>>>
        Result& operator=(Error<G> error)
        {
            storage = std::unexpected<E>(E(error.getError()));
            return *this;
        }

        template <typename G, typename = std::enable_if_t<std::is_constructible_v<E, G>>>
        Result& operator=(G&& error)
        {
            storage = std::unexpected<E>(E(std::forward<G>(error)));
            return *this;
        }

        static Result<T, E> success(T const& value)
        {
            return Result<T, E>(value);
        }

        static Result<T, E> success(T&& value)
        {
            return Result<T, E>(std::move(value));
        }

        static Result<T, E> failure(E const& error)
        {
            return Result<T, E>(Error<E>(error));
        }

        static Result<T, E> failure(E&& error)
        {
            return Result<T, E>(Error<E>(std::move(error)));
        }

        template <typename G, typename = std::enable_if_t<std::is_constructible_v<E, G>>>
        static Result<T, E> failure(G&& error)
        {
            return Result<T, E>(Error<E>(E(std::forward<G>(error))));
        }

        bool hasValue() const
        {
            return storage.has_value();
        }

        bool isError() const
        {
            return !storage.has_value();
        }

        T& getValue()
        {
            return storage.value();
        }

        T const& getValue() const
        {
            return storage.value();
        }

        E& getError()
        {
            return storage.error();
        }

        E const& getError() const
        {
            return storage.error();
        }

        T* operator->()
        {
            return &storage.value();
        }

        T const* operator->() const
        {
            return &storage.getValue();
        }

        T& operator*()
        {
            return storage.getValue();
        }

        T const& operator*() const
        {
            return storage.getValue();
        }

        template <typename... Args>
        T& emplace(Args&&... args)
        {
            return storage.emplace(std::forward<Args>(args)...);
        }

        template <typename U>
        T valueOr(U&& defaultValue) const
        {
            if (storage.hasValue())
            {
                return storage.getValue();
            }

            return static_cast<T>(std::forward<U>(defaultValue));
        }

        template <typename U>
        E errorOr(U&& defaultError) const
        {
            if (!storage.hasValue())
            {
                return storage.error();
            }

            return static_cast<E>(std::forward<U>(defaultError));
        }

        void swapWith(Result& other)
        {
            storage.swap(other.storage);
        }
    };

    template <typename E>
    struct Result<void, E> final
    {
    private:
        std::expected<std::monostate, E> storage;

    public:
        using ErrorType = E;

        Result()
            : storage(std::monostate{})
        {
        }

        Result(Result const&) = default;
        Result(Result&&) = default;
        Result& operator=(Result const&) = default;
        Result& operator=(Result&&) = default;

        explicit Result(std::expected<std::monostate, E> expected)
            : storage(std::move(expected))
        {
        }

        Result(E const& error)
            : storage(std::unexpected<E>(error))
        {
        }

        Result(E&& error)
            : storage(std::unexpected<E>(std::move(error)))
        {
        }

        Result(Error<E> error)
            : storage(error.stdError())
        {
        }

        template <typename G, typename = std::enable_if_t<std::is_constructible_v<E, G>>>
        Result(Error<G> error)
            : storage(std::unexpected<E>(E(error.getError())))
        {
        }

        Result& operator=(E const& error)
        {
            storage = std::unexpected<E>(error);
            return *this;
        }

        Result& operator=(E&& error)
        {
            storage = std::unexpected<E>(std::move(error));
            return *this;
        }

        Result& operator=(Error<E> error)
        {
            storage = error.stdError();
            return *this;
        }

        template <typename G, typename = std::enable_if_t<std::is_constructible_v<E, G>>>
        Result& operator=(Error<G> error)
        {
            storage = std::unexpected<E>(E(error.getError()));
            return *this;
        }

        static Result<void, E> success()
        {
            return Result<void, E>();
        }

        static Result<void, E> failure(E const& error)
        {
            return Result<void, E>(Error<E>(error));
        }

        static Result<void, E> failure(E&& error)
        {
            return Result<void, E>(Error<E>(std::move(error)));
        }

        bool hasValue() const
        {
            return storage.has_value();
        }

        bool isError() const
        {
            return !storage.has_value();
        }

        E& getError()
        {
            return storage.error();
        }

        E const& getError() const
        {
            return storage.error();
        }

        void swapWith(Result& other)
        {
            storage.swap(other.storage);
        }
    };

    template <typename E>
    using ErrorResult = Result<void, E>;

    template <typename E>
    inline ErrorResult<E> makeSuccess()
    {
        return ErrorResult<E>{};
    }

    template <typename E>
    inline Error<E> makeError(E error)
    {
        return Error<E>(std::move(error));
    }

    template <typename T, typename E>
    inline void swap(Result<T, E>& a, Result<T, E>& b)
    {
        a.swapWith(b);
    }

    template <typename T>
    inline Result<T, String> makeError(char const* message)
    {
        return Result<T, String>(Error<String>(String(message)));
    }

    template <typename T>
    inline Result<T, String> makeError(String message)
    {
        return Result<T, String>(Error<String>(std::move(message)));
    }

    template <typename T, typename E>
    inline Result<T, E> makeError(E message)
    {
        return Result<T, E>(Error<E>(std::move(message)));
    }
}
