#pragma once

#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Core/TypeInfo/TypeId.hpp"

#include <algorithm>
#include <cctype>
#include <type_traits>

namespace Mosaic
{
    namespace Internal
    {
        /// @brief Extract type name from function signature at compile time
        template <typename T>
        constexpr StringView getRawTypeName()
        {
#if defined(__clang__) || defined(__GNUC__)
            constexpr auto prefix = StringView{"[T = "};
            constexpr auto suffix = StringView{"]"};
            constexpr auto function = StringView{__PRETTY_FUNCTION__};
#elif defined(_MSC_VER)
            constexpr auto prefix = StringView{"getRawTypeName<"};
            constexpr auto suffix = StringView{">(void)"};
            constexpr auto function = StringView{__FUNCSIG__};
#else
#error "Unsupported compiler for type name extraction"
#endif

            constexpr auto start = function.findFirstOf(prefix) + prefix.getCount();
            constexpr auto end = function.findLastOf(suffix);
            constexpr auto size = end - start;

            return function.substring(start, size);
        }

        /// @brief Clean up type name by removing common prefixes
        constexpr StringView cleanTypeName(StringView rawName)
        {
            // Remove common prefixes
            constexpr StringView prefixes[] = {
                "struct ",
                "class ",
                "enum ",
                "union "};

            for (auto prefix : prefixes)
            {
                if (rawName.getCount() > prefix.getCount() && rawName.substring(0, prefix.getCount()) == prefix)
                {
                    return rawName.substring(prefix.getCount());
                }
            }

            return rawName;
        }

        /// @brief Extract just the type name without namespace
        constexpr StringView getSimpleTypeName(StringView qualifiedName)
        {
            // Find the last top-level scope resolution '::' while ignoring any that
            // appear inside template argument lists (between '<' and '>').
            size_t lastTopLevelScope = StringView::InvalidIndex;
            int depth = 0;

            for (size_t i = 0; i + 1 < qualifiedName.getCount(); ++i)
            {
                char c = qualifiedName[i];

                if (c == '<')
                {
                    ++depth;
                    continue;
                }

                if (c == '>')
                {
                    if (depth > 0)
                        --depth;
                    continue;
                }

                if (depth == 0 && c == ':' && qualifiedName[i + 1] == ':')
                {
                    lastTopLevelScope = i;
                    ++i;  // skip second ':'
                }
            }

            if (lastTopLevelScope != StringView::InvalidIndex)
            {
                return qualifiedName.substring(lastTopLevelScope + 2);
            }

            return qualifiedName;
        }

        /// @brief Convert string_view to String at runtime
        inline String stringViewToString(StringView sv)
        {
            return String(sv.asPointer(), sv.getCount());
        }

        /// @brief Collapse every namespace chain "A::B::C" to just "C" throughout the type string
        inline String unqualifyNamespacesEverywhere(StringView qualified)
        {
            String out;

            size_t const n = qualified.getCount();
            size_t i = 0;

            auto isIdentifierStart = [](char c) -> bool
            {
                return std::isalpha(static_cast<unsigned char>(c)) || c == '_';
            };

            auto isIdentifierChar = [](char c) -> bool
            {
                return std::isalnum(static_cast<unsigned char>(c)) || c == '_';
            };

            auto copyQuoted = [&](char quote)
            {
                out += quote;
                ++i;
                while (i < n)
                {
                    char c = qualified[i++];
                    out += c;

                    if (c == '\\' && i < n)
                    {
                        out += qualified[i++];
                        continue;
                    }

                    if (c == quote)
                    {
                        break;
                    }
                }
            };

            while (i < n)
            {
                char c = qualified[i];

                if (c == '\'' || c == '"')
                {
                    copyQuoted(c);
                    continue;
                }

                if (isIdentifierStart(c))
                {
                    String lastIdentifier;

                    for (;;)
                    {
                        size_t j = i + 1;
                        while (j < n && isIdentifierChar(qualified[j]))
                        {
                            ++j;
                        }

                        lastIdentifier = String(qualified.asPointer() + i, j - i);
                        i = j;

                        size_t k = i;
                        while (k < n && std::isspace(static_cast<unsigned char>(qualified[k])))
                        {
                            ++k;
                        }

                        if (k + 1 < n && qualified[k] == ':' && qualified[k + 1] == ':')
                        {
                            i = k + 2;
                            while (i < n && std::isspace(static_cast<unsigned char>(qualified[i])))
                            {
                                ++i;
                            }
                            continue;
                        }

                        break;
                    }

                    out += lastIdentifier;
                    continue;
                }

                out += c;
                ++i;
            }

            return out;
        }
    }

    /// @brief Get the qualified type name for a type at compile time
    template <typename T>
    constexpr StringView getQualifiedTypeName()
    {
        using CleanType = std::remove_cv_t<std::remove_reference_t<T>>;
        constexpr auto rawName = Internal::getRawTypeName<CleanType>();
        return Internal::cleanTypeName(rawName);
    }

    /// @brief Get the simple type name (without namespace) for a type at compile time
    template <typename T>
    constexpr StringView getSimpleTypeName()
    {
        constexpr auto qualifiedName = getQualifiedTypeName<T>();
        return Internal::getSimpleTypeName(qualifiedName);
    }

    /// @brief Get the qualified type name as a String at runtime
    template <typename T>
    String getQualifiedTypeNameString()
    {
        constexpr auto name = getQualifiedTypeName<T>();
        return Internal::stringViewToString(name);
    }

    /// @brief Get the simple type name as a String at runtime
    template <typename T>
    String getSimpleTypeNameString()
    {
        constexpr auto name = getSimpleTypeName<T>();
        return Internal::stringViewToString(name);
    }

    /// @brief Get a fully-unqualified type name by collapsing namespaces everywhere (runtime)
    template <typename T>
    String getFullyUnqualifiedTypeNameString()
    {
        constexpr auto qualified = getQualifiedTypeName<T>();
        return Internal::unqualifyNamespacesEverywhere(qualified);
    }

    /// @brief Generate TypeId from qualified type name
    template <typename T>
    constexpr TypeId getTypeId()
    {
        constexpr auto qualifiedName = getQualifiedTypeName<T>();
        return fnv1a_hash(qualifiedName);
    }

    /// @brief Compile-time type information structure
    template <typename T>
    struct TypeInfo
    {
        using Type = std::remove_cv_t<std::remove_reference_t<T>>;

        static constexpr StringView QualifiedName = getQualifiedTypeName<T>();
        static constexpr StringView SimpleName = getSimpleTypeName<T>();
        static constexpr TypeId Id = getTypeId<T>();
        static constexpr size_t Size = sizeof(Type);
        static constexpr size_t Alignment = alignof(Type);
    };

    /// @brief Pretty-print a qualified C++ type name for display
    inline String prettifyQualifiedTypeName(StringView qualifiedName)
    {
        String s(qualifiedName);

        auto replaceAll = [](String& str, StringView from, StringView to)
        {
            if (from.isEmpty())
            {
                return;
            }

            size_t pos = 0;
            while ((pos = str.findFirst(from, pos)) != String::InvalidIndex)
            {
                str.replaceAll(pos, from.getCount(), to);
                pos += to.getCount();
            }
        };

        // Normalize vendorized std qualifiers
        replaceAll(s, "std::__1::", "std::");
        replaceAll(s, "std::__cxx11::", "std::");

        // Compress std::function<...> prefix to function<...> and show return type first
        // Also simplify common containers like Vector<T> to vector<T>
        replaceAll(s, "std::function<", "function<");
        replaceAll(s, "Vector<", "Vector<");  // keep std:: prefix for consistency

        // Simplify std::basic_string specializations to String variants
        auto simplifyBasicString = [&]()
        {
            String key = "basic_string<";
            size_t pos = s.findFirst(key);
            if (pos == String::InvalidIndex)
            {
                return;
            }

            // Find the beginning of the std:: qualifier before basic_string
            size_t stdPos = s.findLast("std::", pos);
            if (stdPos == String::InvalidIndex)
            {
                return;
            }

            // Find matching '>' for the template
            size_t start = pos + key.getCount();
            int depth = 1;
            size_t i = start;

            for (; i < s.getCount(); ++i)
            {
                if (s[i] == '<')
                    ++depth;
                else if (s[i] == '>' && --depth == 0)
                    break;
            }

            if (i >= s.getCount())
            {
                return;
            }

            StringView parameters(&s[start], i - start);
            String replacement = "String";
            if (parameters.findFirst("wchar_t") != StringView::InvalidIndex)
            {
                replacement = "std::wstring";
            }
            else if (parameters.findFirst("char16_t") != StringView::InvalidIndex)
            {
                replacement = "std::u16string";
            }
            else if (parameters.findFirst("char32_t") != StringView::InvalidIndex)
            {
                replacement = "std::u32string";
            }

            s.replaceAll(stdPos, (i - stdPos) + 1, replacement);
        };
        simplifyBasicString();

        // Simplify std::chrono::time_point<Clock,...> to std::chrono::Clock::time_point
        auto simplifyTimePoint = [&]()
        {
            String key = "std::chrono::time_point<";
            size_t pos = s.findFirst(key);
            if (pos == String::InvalidIndex)
            {
                return;
            }

            size_t start = pos + key.getCount();
            int depth = 1;
            size_t i = start;

            for (; i < s.getCount(); ++i)
            {
                if (s[i] == '<')
                    ++depth;
                else if (s[i] == '>' && --depth == 0)
                    break;
            }

            if (i >= s.getCount())
            {
                return;
            }

            // Extract template args and get first arg (Clock)
            StringView parameters(&s[start], i - start);
            size_t comma = parameters.findFirstOf(',');
            String clockType = String(parameters.substring(0, comma == StringView::InvalidIndex ? parameters.getCount() : comma));

            // Normalize any vendorized std in clock type
            replaceAll(clockType, "std::__1::", "std::");
            replaceAll(clockType, "std::__cxx11::", "std::");

            // Build replacement
            String replacement = "std::chrono::" + clockType + "::time_point";
            s.replaceAll(pos, (i - pos) + 1, replacement);
        };
        simplifyTimePoint();

        // Generic template parser: recompose Template<parameters> segments safely (no type hardcoding)
        auto simplifyTemplatesGeneric = [&]()
        {
            size_t pos = 0;
            while ((pos = s.findFirstOf('<', pos)) != String::InvalidIndex)
            {
                // Backtrack to find the start of the template name (includes namespace ::)
                size_t baseStart = pos;
                while (baseStart > 0)
                {
                    char c = s[baseStart - 1];

                    if (std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == ':')
                    {
                        --baseStart;
                    }
                    else
                    {
                        break;
                    }
                }
                // Basic guard: require some identifier characters
                if (baseStart == pos)
                {
                    ++pos;
                    continue;
                }

                // Parse to matching '>' accounting for nesting
                int depth = 1;
                size_t end = pos + 1;
                for (; end < s.getCount(); ++end)
                {
                    char c = s[end];

                    if (c == '<')
                    {
                        ++depth;
                    }
                    else if (c == '>' && --depth == 0)
                    {
                        break;
                    }
                }

                if (end >= s.getCount())
                {
                    break;
                }

                // Extract components
                String base = s.substring(baseStart, pos - baseStart);
                String parameters = s.substring(pos + 1, end - (pos + 1));

                // Recompose top-level parameters with normalized commas and minimal spaces
                String rebuilt = base + "<";
                int d = 0;
                bool pendingSpace = false;
                auto pushSpaceIfNeeded = [&]()
                {
                    if (!rebuilt.isEmpty() && rebuilt.back() != ' ' && rebuilt.back() != '<' && rebuilt.back() != ',')
                    {
                        rebuilt += ' ';
                    }

                    pendingSpace = false;
                };

                for (size_t i = 0; i < parameters.getCount(); ++i)
                {
                    char c = parameters[i];

                    if (c == '<')
                    {
                        if (pendingSpace)
                        {
                            pushSpaceIfNeeded();
                        }

                        rebuilt += c;
                        ++d;
                        continue;
                    }

                    if (c == '>')
                    {
                        if (pendingSpace)
                            pushSpaceIfNeeded();
                        rebuilt += c;
                        --d;
                        continue;
                    }

                    if ((c == ' ' || c == '\t' || c == '\n'))
                    {
                        pendingSpace = true;
                        continue;
                    }

                    if (c == ',' && d == 0)
                    {
                        // Trim trailing space
                        while (!rebuilt.isEmpty() && rebuilt.back() == ' ')
                        {
                            rebuilt.removeLast();
                        }

                        rebuilt += ", ";
                        pendingSpace = false;
                        continue;
                    }

                    if (pendingSpace)
                    {
                        pushSpaceIfNeeded();
                    }

                    rebuilt += c;
                }

                // Trim trailing space before closing '>'
                while (!rebuilt.isEmpty() && rebuilt.back() == ' ')
                {
                    rebuilt.removeLast();
                }

                rebuilt += ">";

                // Replace the original segment
                s.replaceAll(baseStart, (end - baseStart) + 1, rebuilt);
                pos = baseStart + rebuilt.getCount();
            }
        };
        simplifyTemplatesGeneric();

        return s;
    }

    /// @brief Get a prettified qualified type name for a type at runtime
    template <typename T>
    String getPrettyTypeNameString()
    {
        return prettifyQualifiedTypeName(getQualifiedTypeName<T>());
    }

/// @brief Helper macro to get type information for the current type within a class
#define MOSAIC_THIS_TYPE_INFO() ::Mosaic::TypeInfo<std::remove_pointer_t<decltype(this)>>

/// @brief Helper to get TypeId for a specific type
#define MOSAIC_TYPE_ID(Type) ::Mosaic::getTypeId<Type>()

/// @brief Helper to get qualified name for a specific type
#define MOSAIC_TYPE_NAME(Type) ::Mosaic::getQualifiedTypeNameString<Type>()

/// @brief Helper to get simple name for a specific type
#define MOSAIC_TYPE_SIMPLE_NAME(Type) ::Mosaic::getSimpleTypeNameString<Type>()
}
