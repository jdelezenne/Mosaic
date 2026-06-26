#pragma once

#include "Mosaic/Core/Common.hpp"
#include "Mosaic/Core/Types.hpp"

#include <algorithm>
#include <format>
#include <functional>
#include <string>
#include <string_view>

namespace Mosaic
{
    struct String;

    struct StringView final
    {
    private:
        std::string_view storage;

    public:
        using value_type = char;
        using size_type = std::string_view::size_type;
        using difference_type = std::string_view::difference_type;
        using const_reference = std::string_view::const_reference;
        using const_pointer = std::string_view::const_pointer;
        using const_iterator = std::string_view::const_iterator;
        using const_reverse_iterator = std::string_view::const_reverse_iterator;

        static constexpr size_type noPosition = std::string_view::npos;
        static constexpr size_type npos = noPosition;

        MOSAIC_DEFAULT_COPYABLE_MOVABLE_CONSTEXPR(StringView);

        constexpr StringView(std::string_view v)
            : storage(v)
        {
        }

        constexpr StringView(std::string const& s)
            : storage(s)
        {
        }

        StringView(String const& s);
        StringView(String const& s, size_type pos, size_type count = StringView::noPosition);

        constexpr StringView(char const* s)
            : storage(s)
        {
        }

        constexpr StringView(char const* s, size_type count)
            : storage(s, count)
        {
        }

        constexpr std::string_view& stdStringView()
        {
            return storage;
        }

        constexpr std::string_view const& stdStringView() const
        {
            return storage;
        }

        constexpr bool isEmpty() const
        {
            return storage.empty();
        }

        constexpr size_type getCount() const
        {
            return storage.size();
        }

        constexpr char const* asPointer() const
        {
            return storage.data();
        }

        constexpr operator std::string_view() const
        {
            return storage;
        }

        constexpr const_iterator begin() const
        {
            return storage.begin();
        }

        constexpr const_iterator cbegin() const
        {
            return storage.begin();
        }

        constexpr const_iterator end() const
        {
            return storage.end();
        }

        constexpr const_iterator cend() const
        {
            return storage.end();
        }

        constexpr const_reverse_iterator rbegin() const
        {
            return storage.rbegin();
        }

        constexpr const_reverse_iterator rend() const
        {
            return storage.rend();
        }

        constexpr const_reverse_iterator crbegin() const
        {
            return storage.crbegin();
        }

        constexpr const_reverse_iterator crend() const
        {
            return storage.crend();
        }

        constexpr const_reference operator[](size_type i) const
        {
            return storage[i];
        }

        constexpr const_reference at(size_type i) const
        {
            return storage.at(i);
        }

        constexpr const_reference front() const
        {
            return storage.front();
        }

        constexpr const_reference back() const
        {
            return storage.back();
        }

        constexpr bool startsWith(StringView prefix) const
        {
            return storage.starts_with(prefix.asPointer());
        }

        constexpr bool startsWith(char ch) const
        {
            return !storage.empty() && storage.front() == ch;
        }

        constexpr bool endsWith(StringView suffix) const
        {
            return storage.ends_with(suffix.asPointer());
        }

        constexpr bool endsWith(char ch) const
        {
            return !storage.empty() && storage.back() == ch;
        }

        constexpr bool contains(StringView needle) const
        {
            return storage.find(needle.asPointer()) != std::string_view::npos;
        }

        constexpr bool contains(char ch) const
        {
            return storage.find(ch) != std::string_view::npos;
        }

        constexpr StringView substring(size_type pos, size_type count = StringView::noPosition) const
        {
            size_type const n = storage.size();
            size_type const start = (pos > n) ? n : pos;
            size_type const maxLen = n - start;
            size_type const len = (count == noPosition || count > maxLen) ? maxLen : count;
            return StringView(storage.data() + start, len);
        }

        constexpr StringView substring(const_iterator first, const_iterator last) const
        {
            size_type const pos = static_cast<size_type>(std::distance(storage.begin(), first));
            size_type const count = static_cast<size_type>(std::distance(first, last));
            return StringView(storage.substr(pos, count));
        }

        constexpr size_type findFirst(StringView sv, size_type pos = 0) const
        {
            return storage.find(sv.asPointer(), pos);
        }

        constexpr size_type findLast(StringView sv, size_type pos = StringView::noPosition) const
        {
            return storage.rfind(sv.asPointer(), pos);
        }

        constexpr size_type findFirstOf(char ch, size_type pos = 0) const
        {
            return storage.find(ch, pos);
        }

        constexpr size_type findFirstOf(StringView sv, size_type pos = 0) const
        {
            return storage.find(sv.asPointer(), pos);
        }

        constexpr size_type findLastOf(char ch, size_type pos = StringView::noPosition) const
        {
            return storage.find_last_of(ch, pos);
        }

        constexpr size_type findLastOf(StringView chars, size_type pos = StringView::noPosition) const
        {
            return storage.find_last_of(chars.asPointer(), pos);
        }

        constexpr size_type findFirstNotOf(char ch, size_type pos = 0) const
        {
            return storage.find_first_not_of(ch, pos);
        }

        constexpr size_type findFirstNotOf(StringView chars, size_type pos = 0) const
        {
            return storage.find_first_not_of(chars.asPointer(), pos);
        }

        constexpr size_type findLastNotOf(char ch, size_type pos = StringView::noPosition) const
        {
            return storage.find_last_not_of(ch, pos);
        }

        constexpr size_type findLastNotOf(StringView chars, size_type pos = StringView::noPosition) const
        {
            return storage.find_last_not_of(chars.asPointer(), pos);
        }

        constexpr Optional<size_type> firstIndexOf(char ch, size_type pos = 0) const
        {
            size_type const idx = findFirstOf(ch, pos);
            return (idx == noPosition) ? Optional<size_type>() : Optional<size_type>(idx);
        }

        constexpr Optional<size_type> firstIndexOf(StringView sv, size_type pos = 0) const
        {
            size_type const idx = findFirstOf(sv, pos);
            return (idx == noPosition) ? Optional<size_type>() : Optional<size_type>(idx);
        }

        constexpr Optional<size_type> lastIndexOf(char ch, size_type pos = StringView::noPosition) const
        {
            size_type const idx = findLastOf(ch, pos);
            return (idx == noPosition) ? Optional<size_type>() : Optional<size_type>(idx);
        }

        constexpr Optional<size_type> lastIndexOf(StringView chars, size_type pos = StringView::noPosition) const
        {
            size_type const idx = findLastOf(chars, pos);
            return (idx == noPosition) ? Optional<size_type>() : Optional<size_type>(idx);
        }

        constexpr Optional<size_type> firstIndexNotOf(char ch, size_type pos = 0) const
        {
            size_type const idx = findFirstNotOf(ch, pos);
            return (idx == noPosition) ? Optional<size_type>() : Optional<size_type>(idx);
        }

        constexpr Optional<size_type> firstIndexNotOf(StringView chars, size_type pos = 0) const
        {
            size_type const idx = findFirstNotOf(chars, pos);
            return (idx == noPosition) ? Optional<size_type>() : Optional<size_type>(idx);
        }

        constexpr Optional<size_type> lastIndexNotOf(char ch, size_type pos = StringView::noPosition) const
        {
            size_type const idx = findLastNotOf(ch, pos);
            return (idx == noPosition) ? Optional<size_type>() : Optional<size_type>(idx);
        }

        constexpr Optional<size_type> lastIndexNotOf(StringView chars, size_type pos = StringView::noPosition) const
        {
            size_type const idx = findLastNotOf(chars, pos);
            return (idx == noPosition) ? Optional<size_type>() : Optional<size_type>(idx);
        }

        template <typename Predicate>
        constexpr Optional<size_type> firstWhere(Predicate predicate, size_type pos = 0) const
        {
            size_type const n = getCount();
            if (pos > n)
            {
                return {};
            }
            for (size_type i = pos; i < n; ++i)
            {
                if (predicate(storage[i]))
                {
                    return i;
                }
            }
            return {};
        }

        template <typename Predicate>
        constexpr Optional<size_type> lastWhere(Predicate predicate) const
        {
            size_type const n = getCount();
            if (n == 0)
            {
                return {};
            }
            for (size_type i = n; i > 0; --i)
            {
                size_type const idx = i - 1;
                if (predicate(storage[idx]))
                {
                    return idx;
                }
            }
            return {};
        }

        template <typename Predicate>
        constexpr bool containsWhere(Predicate predicate) const
        {
            return firstWhere(predicate).has_value();
        }

        template <typename Predicate>
        constexpr bool any(Predicate predicate) const
        {
            return std::any_of(storage.begin(), storage.end(), predicate);
        }

        template <typename Predicate>
        constexpr bool all(Predicate predicate) const
        {
            return std::all_of(storage.begin(), storage.end(), predicate);
        }

        template <typename Predicate>
        constexpr bool none(Predicate predicate) const
        {
            return std::none_of(storage.begin(), storage.end(), predicate);
        }

        constexpr bool anyOf(StringView chars) const
        {
            return findFirstOf(chars) != noPosition;
        }

        constexpr bool allOf(StringView chars) const
        {
            return findFirstNotOf(chars) == noPosition;
        }

        constexpr bool noneOf(StringView chars) const
        {
            return findFirstOf(chars) == noPosition;
        }

        constexpr void removePrefix(size_type n)
        {
            storage.remove_prefix(n);
        }

        constexpr void removeSuffix(size_type n)
        {
            storage.remove_suffix(n);
        }

        constexpr int compare(StringView other) const
        {
            return storage.compare(other.storage);
        }

        constexpr int compare(char const* other) const
        {
            return storage.compare(other);
        }

        static constexpr int compare(StringView a, StringView b)
        {
            return a.storage.compare(b.storage);
        }

        static constexpr int compare(char const* a, char const* b)
        {
            return std::string_view(a).compare(std::string_view(b));
        }
    };

    inline constexpr bool operator==(StringView const& a, StringView const& b)
    {
        return static_cast<std::string_view>(a) == static_cast<std::string_view>(b);
    }

    inline constexpr bool operator!=(StringView const& a, StringView const& b)
    {
        return !(a == b);
    }
}

namespace std
{
    template <>
    struct hash<Mosaic::StringView>
    {
        size_t operator()(Mosaic::StringView const& s) const
        {
            return std::hash<std::string_view>{}(static_cast<std::string_view>(s));
        }
    };

    template <>
    struct formatter<Mosaic::StringView, char> : std::formatter<std::string_view, char>
    {
        template <class FormatContext>
        auto format(Mosaic::StringView const& s, FormatContext& ctx) const
        {
            return std::formatter<std::string_view, char>::format(static_cast<std::string_view>(s), ctx);
        }
    };
}
