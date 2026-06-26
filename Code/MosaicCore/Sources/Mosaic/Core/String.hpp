#pragma once

#include "Mosaic/Core/Common.hpp"
#include "Mosaic/Core/StringView.hpp"
#include "Mosaic/Core/Types.hpp"

#include <format>
#include <functional>
#include <ostream>
#include <string>
#include <string_view>
#include <type_traits>

namespace Mosaic
{
    struct String final
    {
    private:
        std::string storage;

    public:
        using value_type = char;
        using size_type = std::string::size_type;
        using difference_type = std::string::difference_type;
        using reference = std::string::reference;
        using const_reference = std::string::const_reference;
        using pointer = std::string::pointer;
        using const_pointer = std::string::const_pointer;
        using iterator = std::string::iterator;
        using const_iterator = std::string::const_iterator;
        using reverse_iterator = std::string::reverse_iterator;
        using const_reverse_iterator = std::string::const_reverse_iterator;

        static constexpr size_type noPosition = std::string::npos;
        static constexpr size_type npos = noPosition;

        MOSAIC_DEFAULT_COPYABLE_MOVABLE(String);

        String(std::string s)
            : storage(std::move(s))
        {
        }

        String(StringView sv)
            : storage(static_cast<std::string_view>(sv))
        {
        }

        String(char const* s)
            : storage(s)
        {
        }

        String(char const* s, size_type count)
            : storage(s, count)
        {
        }

        String(std::initializer_list<char> il)
            : storage(il)
        {
        }

        String(size_type count, char ch)
            : storage(count, ch)
        {
        }

        template <typename InputIter, typename = std::enable_if_t<!std::is_integral_v<InputIter>>>
        String(InputIter first, InputIter last)
            : storage(first, last)
        {
        }

        std::string& stdString()
        {
            return storage;
        }

        std::string const& stdString() const
        {
            return storage;
        }

        operator std::string_view() const
        {
            return std::string_view(storage);
        }

        constexpr bool isEmpty() const
        {
            return storage.empty();
        }

        constexpr size_type getCount() const
        {
            return storage.size();
        }

        constexpr int compare(StringView other) const
        {
            return storage.compare(static_cast<std::string_view>(other));
        }

        constexpr int compare(char const* other) const
        {
            return storage.compare(other);
        }

        static constexpr int compare(StringView a, StringView b)
        {
            return static_cast<std::string_view>(a).compare(static_cast<std::string_view>(b));
        }

        static constexpr int compare(char const* a, char const* b)
        {
            return std::string_view(a).compare(std::string_view(b));
        }

        size_type getCapacity() const
        {
            return storage.capacity();
        }

        void reserve(size_type newCap)
        {
            storage.reserve(newCap);
        }

        void shrinkToFit()
        {
            storage.shrink_to_fit();
        }

        void resize(size_type count)
        {
            storage.resize(count);
        }

        void resize(size_type count, char ch)
        {
            storage.resize(count, ch);
        }

        reference getAt(size_type index)
        {
            return storage.at(index);
        }

        const_reference getAt(size_type index) const
        {
            return storage.at(index);
        }

        constexpr char const* asPointer() const
        {
            return storage.data();
        }

        char* asMutablePointer()
        {
            return storage.data();
        }

        void pushLast(char ch)
        {
            storage.push_back(ch);
        }

        void pushBack(char ch)
        {
            storage.push_back(ch);
        }

        String& append(StringView sv)
        {
            storage.append(static_cast<std::string_view>(sv));
            return *this;
        }

        String& append(char ch)
        {
            storage.push_back(ch);
            return *this;
        }

        String& append(char const* data, size_type count)
        {
            storage.append(data, count);
            return *this;
        }

        String& insert(size_type pos, StringView sv)
        {
            storage.insert(pos, static_cast<std::string_view>(sv));
            return *this;
        }

        String& insert(size_type pos, char ch)
        {
            storage.insert(pos, 1, ch);
            return *this;
        }

        String& insert(size_type pos, size_type count, char ch)
        {
            storage.insert(pos, count, ch);
            return *this;
        }

        iterator insert(iterator pos, char ch)
        {
            return storage.insert(pos, ch);
        }

        iterator insert(iterator pos, size_type count, char ch)
        {
            return storage.insert(pos, count, ch);
        }

        iterator insert(iterator pos, StringView sv)
        {
            return storage.insert(pos, sv.begin(), sv.end());
        }

        String& replaceAll(StringView sv)
        {
            storage.assign(sv.asPointer(), sv.getCount());
            return *this;
        }

        String& replaceAll(char const* data, size_type count)
        {
            storage.assign(data, count);
            return *this;
        }

        void swap(String& other)
        {
            storage.swap(other.storage);
        }

        Optional<char> popLast()
        {
            if (storage.empty())
            {
                return {};
            }

            char const ch = storage.back();
            storage.pop_back();
            return ch;
        }

        Optional<char> removeLast()
        {
            return popLast();
        }

        String& removeRange(size_type pos, Optional<size_type> count = {})
        {
            storage.erase(pos, count.getValueOr(std::string::npos));
            return *this;
        }

        iterator removeRange(const_iterator first, const_iterator last)
        {
            return storage.erase(first, last);
        }

        iterator removeAt(const_iterator pos)
        {
            return storage.erase(pos);
        }

        Mosaic::Optional<char> removeAtIndex(size_type index)
        {
            if (index >= storage.size())
            {
                return {};
            }

            char const ch = storage[index];
            storage.erase(index, 1);
            return ch;
        }

        void removeAll()
        {
            storage.clear();
        }

        String& replaceAll(size_type pos, size_type count, StringView to)
        {
            storage.replace(pos, count, static_cast<std::string_view>(to));
            return *this;
        }

        constexpr bool startsWith(StringView prefix) const
        {
            return storage.starts_with(static_cast<std::string_view>(prefix));
        }

        constexpr bool startsWith(char ch) const
        {
            return !storage.empty() && storage.front() == ch;
        }

        constexpr bool endsWith(StringView suffix) const
        {
            return storage.ends_with(static_cast<std::string_view>(suffix));
        }

        constexpr bool endsWith(char ch) const
        {
            return !storage.empty() && storage.back() == ch;
        }

        constexpr bool contains(StringView needle) const
        {
            return storage.find(static_cast<std::string_view>(needle)) != std::string::npos;
        }

        constexpr bool contains(char ch) const
        {
            return storage.find(ch) != std::string::npos;
        }

        String substring(size_type pos, size_type count = String::noPosition) const
        {
            return String(storage.substr(pos, count));
        }

        String substring(const_iterator first, const_iterator last) const
        {
            size_type const pos = static_cast<size_type>(std::distance(storage.cbegin(), first));
            size_type const count = static_cast<size_type>(std::distance(first, last));
            return String(storage.substr(pos, count));
        }

        constexpr size_type findFirst(StringView sv, size_type pos = 0) const
        {
            return storage.find(static_cast<std::string_view>(sv), pos);
        }

        constexpr size_type findLast(StringView sv, size_type pos = String::noPosition) const
        {
            return storage.rfind(static_cast<std::string_view>(sv), pos);
        }

        constexpr size_type findFirstOf(char ch, size_type pos = 0) const
        {
            size_type const index = storage.find_first_of(ch, pos);
            return (index == std::string::npos) ? noPosition : index;
        }

        constexpr size_type findLastOf(char ch, size_type pos = String::noPosition) const
        {
            size_type const index = storage.find_last_of(ch, pos);
            return (index == std::string::npos) ? noPosition : index;
        }

        constexpr size_type findFirstOf(StringView sv, size_type pos = 0) const
        {
            size_type const index = storage.find_first_of(static_cast<std::string_view>(sv), pos);
            return (index == std::string::npos) ? noPosition : index;
        }

        constexpr size_type findLastOf(StringView sv, size_type pos = String::noPosition) const
        {
            size_type const index = storage.find_last_of(static_cast<std::string_view>(sv), pos);
            return (index == std::string::npos) ? noPosition : index;
        }

        constexpr size_type findFirstNotOf(char ch, size_type pos = 0) const
        {
            size_type const index = storage.find_first_not_of(ch, pos);
            return (index == std::string::npos) ? noPosition : index;
        }

        constexpr size_type findLastNotOf(char ch, size_type pos = String::noPosition) const
        {
            size_type const index = storage.find_last_not_of(ch, pos);
            return (index == std::string::npos) ? noPosition : index;
        }

        constexpr size_type findFirstNotOf(StringView sv, size_type pos = 0) const
        {
            size_type const index = storage.find_first_not_of(static_cast<std::string_view>(sv), pos);
            return (index == std::string::npos) ? noPosition : index;
        }

        constexpr size_type findLastNotOf(StringView sv, size_type pos = String::noPosition) const
        {
            size_type const index = storage.find_last_not_of(static_cast<std::string_view>(sv), pos);
            return (index == std::string::npos) ? noPosition : index;
        }

        constexpr Optional<size_type> firstIndexOf(char ch, size_type pos = 0) const
        {
            size_type const idx = findFirstOf(ch, pos);
            return (idx == noPosition) ? Optional<size_type>() : Optional<size_type>(idx);
        }

        constexpr Optional<size_type> lastIndexOf(char ch, size_type pos = String::noPosition) const
        {
            size_type const idx = findLastOf(ch, pos);
            return (idx == noPosition) ? Optional<size_type>() : Optional<size_type>(idx);
        }

        constexpr Optional<size_type> firstIndex(StringView sv, size_type pos = 0) const
        {
            size_type const idx = storage.find(sv.asPointer(), pos);
            return (idx == noPosition) ? Optional<size_type>() : Optional<size_type>(idx);
        }

        constexpr Optional<size_type> lastIndexWith(StringView sv, size_type pos = String::noPosition) const
        {
            size_type const idx = storage.rfind(sv.asPointer(), pos);
            return (idx == noPosition) ? Optional<size_type>() : Optional<size_type>(idx);
        }

        constexpr Optional<size_type> firstIndexNotOf(char ch, size_type pos = 0) const
        {
            size_type const idx = findFirstNotOf(ch, pos);
            return (idx == noPosition) ? Optional<size_type>() : Optional<size_type>(idx);
        }

        constexpr Optional<size_type> lastIndexNotOf(char ch, size_type pos = String::noPosition) const
        {
            size_type const idx = findLastNotOf(ch, pos);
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

        bool removePrefix(StringView prefix)
        {
            if (!startsWith(prefix))
            {
                return false;
            }
            storage.erase(0, prefix.getCount());
            return true;
        }

        bool removeSuffix(StringView suffix)
        {
            if (!endsWith(suffix))
            {
                return false;
            }
            storage.erase(storage.size() - suffix.getCount());
            return true;
        }

        String& operator+=(char ch)
        {
            storage.push_back(ch);
            return *this;
        }

        String& operator+=(StringView sv)
        {
            storage.append(static_cast<std::string_view>(sv));
            return *this;
        }

        String& operator+=(String const& other)
        {
            storage.append(other.storage);
            return *this;
        }

        String& operator+=(char const* cstr)
        {
            storage.append(cstr);
            return *this;
        }

        String& operator+=(std::string const& s)
        {
            storage.append(s);
            return *this;
        }

#pragma region StdCompatibility
        reference operator[](size_type i)
        {
            return storage[i];
        }

        const_reference operator[](size_type i) const
        {
            return storage[i];
        }

        reference front()
        {
            return storage.front();
        }

        const_reference front() const
        {
            return storage.front();
        }

        reference back()
        {
            return storage.back();
        }

        const_reference back() const
        {
            return storage.back();
        }

        // Provide std::string compatibility for output iterators
        void push_back(char ch)
        {
            storage.push_back(ch);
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

        reverse_iterator rend()
        {
            return storage.rend();
        }

        const_reverse_iterator rend() const
        {
            return storage.rend();
        }

        const_reverse_iterator crbegin() const
        {
            return storage.crbegin();
        }

        const_reverse_iterator crend() const
        {
            return storage.crend();
        }
#pragma endregion
    };

    constexpr bool operator==(String const& a, String const& b)
    {
        return static_cast<std::string_view>(a) == static_cast<std::string_view>(b);
    }

    constexpr bool operator!=(String const& a, String const& b)
    {
        return !(a == b);
    }

    constexpr bool operator<(String const& a, String const& b)
    {
        return static_cast<std::string_view>(a) < static_cast<std::string_view>(b);
    }

    constexpr bool operator<=(String const& a, String const& b)
    {
        return !(b < a);
    }

    constexpr bool operator>(String const& a, String const& b)
    {
        return b < a;
    }

    constexpr bool operator>=(String const& a, String const& b)
    {
        return !(a < b);
    }

    constexpr bool operator==(String const& a, StringView const& b)
    {
        return static_cast<std::string_view>(a) == static_cast<std::string_view>(b);
    }

    constexpr bool operator==(StringView const& a, String const& b)
    {
        return static_cast<std::string_view>(a) == static_cast<std::string_view>(b);
    }

    constexpr bool operator<(String const& a, StringView const& b)
    {
        return static_cast<std::string_view>(a) < static_cast<std::string_view>(b);
    }

    constexpr bool operator<(StringView const& a, String const& b)
    {
        return static_cast<std::string_view>(a) < static_cast<std::string_view>(b);
    }

    constexpr bool operator==(String const& a, char const* b)
    {
        return static_cast<std::string_view>(a) == b;
    }

    constexpr bool operator==(char const* a, String const& b)
    {
        return std::string_view(a) == static_cast<std::string_view>(b);
    }

    constexpr bool operator!=(String const& a, char const* b)
    {
        return !(a == b);
    }

    constexpr bool operator!=(char const* a, String const& b)
    {
        return !(a == b);
    }

    inline String operator+(String const& a, String const& b)
    {
        String r;
        r.stdString().reserve(a.getCount() + b.getCount());
        r += a;
        r += b;
        return r;
    }

    inline String operator+(String const& a, StringView const& b)
    {
        String r;
        r.stdString().reserve(a.getCount() + b.getCount());
        r += a;
        r += b;
        return r;
    }

    inline String operator+(StringView const& a, String const& b)
    {
        String r;
        r.stdString().reserve(a.getCount() + b.getCount());
        r += a;
        r += b;
        return r;
    }

    inline String operator+(String const& a, char const* b)
    {
        return a.stdString() + b;
    }

    inline String operator+(char const* a, String const& b)
    {
        return a + b.stdString();
    }

    inline String operator+(String const& a, char b)
    {
        String r;
        r.stdString().reserve(a.getCount() + 1);
        r += a;
        r += StringView(&b, 1);
        return r;
    }

    inline String operator+(char a, String const& b)
    {
        String r;
        r.stdString().reserve(b.getCount() + 1);
        r += StringView(&a, 1);
        r += b;
        return r;
    }

    inline std::ostream& operator<<(std::ostream& os, String const& s)
    {
        os << static_cast<std::string_view>(s);
        return os;
    }

    inline std::ostream& operator<<(std::ostream& os, StringView const& sv)
    {
        os << static_cast<std::string_view>(sv);
        return os;
    }
}

namespace std
{
    template <>
    struct hash<Mosaic::String>
    {
        size_t operator()(Mosaic::String const& s) const
        {
            return std::hash<std::string_view>{}(static_cast<std::string_view>(s));
        }
    };

    template <>
    struct formatter<Mosaic::String, char> : std::formatter<std::string_view, char>
    {
        template <class FormatContext>
        auto format(Mosaic::String const& s, FormatContext& ctx) const
        {
            return std::formatter<std::string_view, char>::format(static_cast<std::string_view>(s), ctx);
        }
    };
}

namespace Mosaic
{
    /// @brief Format a string using std::format-style compile-time checked format string.
    template <typename... Args>
    inline String format(std::format_string<Args...> fmt, Args&&... args)
    {
        return std::format(fmt, std::forward<Args>(args)...);
    }

    /// @brief Transparent hasher for heterogeneous lookup with String, StringView, and char const*.
    struct StringHashTransparent
    {
        using is_transparent = void;

        size_t operator()(String const& s) const
        {
            return std::hash<std::string_view>{}(static_cast<std::string_view>(s));
        }

        size_t operator()(StringView const& sv) const
        {
            return std::hash<std::string_view>{}(static_cast<std::string_view>(sv));
        }

        size_t operator()(char const* s) const
        {
            return std::hash<std::string_view>{}(std::string_view(s));
        }
    };

    /// @brief Transparent equality comparator for heterogeneous lookup with String, StringView, and char const*.
    struct StringEqualTransparent
    {
        using is_transparent = void;

        bool operator()(String const& a, String const& b) const
        {
            return static_cast<std::string_view>(a) == static_cast<std::string_view>(b);
        }

        bool operator()(String const& a, StringView const& b) const
        {
            return static_cast<std::string_view>(a) == static_cast<std::string_view>(b);
        }

        bool operator()(StringView const& a, String const& b) const
        {
            return static_cast<std::string_view>(a) == static_cast<std::string_view>(b);
        }

        bool operator()(String const& a, char const* b) const
        {
            return static_cast<std::string_view>(a) == std::string_view(b);
        }

        bool operator()(char const* a, String const& b) const
        {
            return std::string_view(a) == static_cast<std::string_view>(b);
        }
    };
}
