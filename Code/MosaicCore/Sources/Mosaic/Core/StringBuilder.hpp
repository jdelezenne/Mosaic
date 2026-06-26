#pragma once

#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/StringView.hpp"
#include "Mosaic/Storage/Stream.hpp"

#include <format>
#include <iterator>

namespace Mosaic
{
    class StringBuilder final
    {
    private:
        String buffer;

    public:
        StringBuilder() = default;

        explicit StringBuilder(usize reserveCapacity)
        {
            buffer.reserve(static_cast<String::size_type>(reserveCapacity));
        }

        explicit StringBuilder(StringView initial)
            : buffer(initial)
        {
        }

        /// @brief Remove all contents.
        void clear()
        {
            buffer.resize(0);
        }

        /// @brief Ensure capacity for at least count characters.
        void reserve(usize count)
        {
            buffer.reserve(static_cast<String::size_type>(count));
        }

        /// @brief Current character count.
        usize getCount() const
        {
            return static_cast<usize>(buffer.getCount());
        }

        /// @brief Whether the builder is empty.
        bool isEmpty() const
        {
            return buffer.isEmpty();
        }

        /// @brief View of the current contents.
        StringView getView() const
        {
            return StringView(buffer);
        }

        /// @brief Copy contents to a Mosaic::String.
        String toString() const
        {
            return buffer;
        }

        /// @brief Move contents out as a Mosaic::String and reset the builder.
        String takeString()
        {
            String out;
            out.swap(buffer);
            return out;
        }

        /// @brief Append a single character.
        StringBuilder& append(char ch)
        {
            buffer.pushBack(ch);
            return *this;
        }

        /// @brief Append raw character data.
        StringBuilder& append(char const* data, usize count)
        {
            buffer.append(data, static_cast<String::size_type>(count));
            return *this;
        }

        /// @brief Append a string view.
        StringBuilder& append(StringView sv)
        {
            buffer.append(sv.asPointer(), static_cast<String::size_type>(sv.getCount()));
            return *this;
        }

        /// @brief Append a Mosaic String.
        StringBuilder& append(String const& s)
        {
            buffer.append(s);
            return *this;
        }

        /// @brief Append a C-string.
        StringBuilder& append(char const* s)
        {
            buffer += s;
            return *this;
        }

        /// @brief Append a std::string_view.
        StringBuilder& append(std::string_view sv)
        {
            buffer.append(sv.data(), static_cast<String::size_type>(sv.size()));
            return *this;
        }

        /// @brief Append a newline character ('\n').
        StringBuilder& appendLine()
        {
            buffer.pushBack('\n');
            return *this;
        }

        /// @brief Append text followed by a newline.
        StringBuilder& appendLine(StringView sv)
        {
            append(sv);
            buffer.pushBack('\n');
            return *this;
        }

        /// @brief Append C-string followed by a newline.
        StringBuilder& appendLine(char const* s)
        {
            append(s);
            buffer.pushBack('\n');
            return *this;
        }

        /// @brief Append formatted text using std::format-style compile-time checked format.
        template <typename... Args>
        StringBuilder& appendFormat(std::format_string<Args...> fmt, Args&&... args)
        {
            std::format_to(std::back_inserter(buffer), fmt, std::forward<Args>(args)...);
            return *this;
        }

        /// @brief Append formatted text from a runtime format string.
        StringBuilder& appendFormat(StringView fmt, std::format_args args)
        {
            std::vformat_to(std::back_inserter(buffer), static_cast<std::string_view>(fmt), args);
            return *this;
        }

        /// @brief Variadic helper for runtime format strings.
        template <typename... Args>
        StringBuilder& appendFormatRuntime(StringView fmt, Args&&... args)
        {
            return appendFormat(fmt, std::make_format_args(std::forward<Args>(args)...));
        }

        /// @brief Append formatted text followed by a newline.
        template <typename... Args>
        StringBuilder& appendLineFormat(std::format_string<Args...> fmt, Args&&... args)
        {
            appendFormat(fmt, std::forward<Args>(args)...);
            buffer.pushBack('\n');
            return *this;
        }

        /// @brief Append a list of items separated by a delimiter. Items must be formattable with `{}`.
        template <typename Iterable>
        StringBuilder& appendJoin(Iterable const& items, StringView delimiter)
        {
            bool first = true;
            for (auto const& item : items)
            {
                if (!first)
                {
                    append(delimiter);
                }
                first = false;
                std::format_to(std::back_inserter(buffer), "{}", item);
            }
            return *this;
        }

        /// @brief Write the current contents to a Stream. Returns true on success.
        bool writeToStream(Stream& stream) const
        {
            if (!stream.canWrite())
            {
                return false;
            }
            usize const total = static_cast<usize>(buffer.getCount());
            if (total == 0)
            {
                return true;
            }
            usize const written = stream.write(buffer.asPointer(), total);
            return written == total;
        }
    };
}


