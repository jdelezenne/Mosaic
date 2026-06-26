#pragma once

#include <optional>
#include <utility>
#include <type_traits>

namespace Mosaic
{
    /// @brief Alias for std::nullopt_t used with Mosaic::Optional
    using NilOption = std::nullopt_t;

    /// @brief Constant representing an empty Optional value
    inline constexpr NilOption nilOption = std::nullopt;

    template <typename T>
    struct Optional final
    {
    private:
        std::optional<T> storage;

    public:
        using value_type = T;

        Optional() = default;
        Optional(Optional const&) = default;
        Optional(Optional&&) = default;
        Optional& operator=(Optional const&) = default;
        Optional& operator=(Optional&&) = default;
        ~Optional() = default;

        Optional(NilOption)
            : storage(std::nullopt)
        {
        }

        Optional(T const& value)
            : storage(value)
        {
        }

        Optional(T&& value)
            : storage(std::move(value))
        {
        }

        template <typename U = T, typename = std::enable_if_t<
            !std::is_same_v<std::decay_t<U>, Optional> &&
            !std::is_same_v<std::decay_t<U>, NilOption> &&
            std::is_constructible_v<T, U>>>
        Optional(U&& value)
            : storage(std::forward<U>(value))
        {
        }

        Optional& operator=(NilOption) noexcept
        {
            storage = std::nullopt;
            return *this;
        }

        Optional& operator=(T const& value)
        {
            storage = value;
            return *this;
        }

        Optional& operator=(T&& value)
        {
            storage = std::move(value);
            return *this;
        }

        template <typename U = T, typename = std::enable_if_t<
            !std::is_same_v<std::decay_t<U>, Optional> &&
            !std::is_same_v<std::decay_t<U>, NilOption> &&
            std::is_constructible_v<T, U> &&
            std::is_assignable_v<T&, U>>>
        Optional& operator=(U&& value)
        {
            storage = std::forward<U>(value);
            return *this;
        }

        bool hasValue() const
        {
            return storage.has_value();
        }

        bool contains(T const& value) const
        {
            return storage.has_value() && (*storage == value);
        }

        explicit operator bool() const
        {
            return storage.has_value();
        }

        T& getValue()
        {
            return storage.value();
        }

        T const& getValue() const
        {
            return storage.value();
        }

        template <typename U>
        T getValueOr(U&& defaultValue) const
        {
            return storage.has_value() ? *storage : static_cast<T>(std::forward<U>(defaultValue));
        }

        template <typename F>
        T getValueOrElse(F&& factory) const
        {
            if (storage.has_value())
            {
                return *storage;
            }

            return static_cast<T>(factory());
        }

        template <typename Predicate>
        bool hasValueAnd(Predicate&& predicate) const
        {
            return storage.has_value() && static_cast<bool>(predicate(*storage));
        }

        template <typename... Args>
        T& emplace(Args&&... args)
        {
            return storage.emplace(std::forward<Args>(args)...);
        }

        void reset() noexcept
        {
            storage.reset();
        }

        T* operator->()
        {
            return &storage.value();
        }

        T const* operator->() const
        {
            return &storage.value();
        }

        T& operator*()
        {
            return storage.value();
        }

        T const& operator*() const
        {
            return storage.value();
        }

        std::optional<T>& stdOptional()
        {
            return storage;
        }

        std::optional<T> const& stdOptional() const
        {
            return storage;
        }

        friend bool operator==(Optional const& lhs, Optional const& rhs)
        {
            return lhs.storage == rhs.storage;
        }

        friend bool operator!=(Optional const& lhs, Optional const& rhs)
        {
            return !(lhs == rhs);
        }

        friend bool operator==(Optional const& lhs, NilOption) noexcept
        {
            return !lhs.storage.has_value();
        }

        friend bool operator==(NilOption, Optional const& rhs) noexcept
        {
            return !rhs.storage.has_value();
        }

        friend bool operator!=(Optional const& lhs, NilOption) noexcept
        {
            return lhs.storage.has_value();
        }

        friend bool operator!=(NilOption, Optional const& rhs) noexcept
        {
            return rhs.storage.has_value();
        }
    };
    
    template <typename T>
    inline Optional<std::decay_t<T>> makeOptional(T&& value)
    {
        return Optional<std::decay_t<T>>(std::forward<T>(value));
    }

    template <typename T, typename... Args>
    inline Optional<T> makeOptional(Args&&... args)
    {
        return Optional<T>(T(std::forward<Args>(args)...));
    }
}
