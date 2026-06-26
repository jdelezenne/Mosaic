#pragma once

#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/StringView.hpp"

#include <iterator>

namespace Mosaic
{
    class Path final
    {
    private:
        String pathString;

    public:
        class ComponentIterator
        {
        private:
            String source;
            usize currentStart = 0;
            usize currentLen = 0;
            bool atEnd = true;

            void advanceFrom(usize fromPos);

        public:
            using iterator_category = std::forward_iterator_tag;
            using value_type = Path;
            using difference_type = std::ptrdiff_t;
            using pointer = void;
            using reference = void;

            ComponentIterator() = default;
            explicit ComponentIterator(String src, bool toEnd);

            value_type operator*() const;
            ComponentIterator& operator++();
            ComponentIterator operator++(int);

            bool operator==(ComponentIterator const& other) const;
            bool operator!=(ComponentIterator const& other) const;
        };
        /// @brief Construct an empty path.
        Path();

        /// @brief Construct a path from a C string.
        Path(char const* path);

        /// @brief Construct a path from a String.
        Path(String path);

        /// @brief Get the path as a String reference.
        /// @return Stored path string.
        String const& string() const;

        /// @brief Check if the path is empty.
        /// @return True if empty.
        bool isEmpty() const
        {
            return pathString.isEmpty();
        }

        /// @brief Check if the path is absolute.
        /// @return True if absolute on the current platform.
        bool isAbsolute() const;

        bool hasExtension() const;

        /// @brief Return a normalized version of this path.
        /// Resolves ".", ".." and normalizes separators.
        /// @return Normalized path.
        Path lexicallyNormal() const;

        /// @brief Get the filename component of the path.
        /// @return Filename (last segment) as string.
        String filename() const;

        /// @brief Get the extension (including leading dot) of the path.
        /// @return Extension or empty string if none.
        String extension() const;

        /// @brief Get the stem (filename without extension) of the path.
        /// @return Stem string.
        String stem() const;

        /// @brief Get the parent directory of the path.
        /// @return Parent path.
        Path parentPath() const;

        /// @brief Check if the path has a parent directory component.
        /// @return True if a parent directory exists.
        bool hasParentPath() const;

        /// @brief Get the root component of the path (e.g., "/" or "C:\").
        /// @return Root path; empty if none.
        Path rootPath() const;

        /// @brief Compute the path of this object relative to the root directory.
        /// @return Relative path when possible; otherwise returns this path unchanged.
        Path relativePath() const;

        /// @brief Compute this path relative to a given base directory.
        /// @param base Base directory path.
        /// @return Relative path if computable, otherwise this path.
        Path relative(Path const& base) const;

        /// @brief Replace the filename extension with a new one (without leading dot).
        /// @param newExtension New extension (no dot) or empty to remove.
        /// @return Path with replaced extension.
        Path replaceExtension(StringView newExtension) const;

        /// @brief Return a copy with native separators for the current platform.
        Path toNativeSeparators() const;

        /// @brief Return a copy normalized to preferred separators ('/' internally).
        Path makePreferred() const;

        /// @brief Join a segment to this path and return the result.
        /// @param segment Path segment to append.
        /// @return New joined path.
        Path join(String const& segment) const;

        /// @brief Join another path to this path using operator/.
        Path operator/(Path const& segment) const;

        /// @brief Join a C-string segment using operator/.
        Path operator/(char const* segment) const;

        /// @brief Join a Mosaic String segment using operator/.
        Path operator/(String const& segment) const;

        /// @brief Append another path to this path in place using operator/=.
        Path& operator/=(Path const& segment);

        /// @brief Append a C-string segment in place using operator/=.
        Path& operator/=(char const* segment);

        /// @brief Append a StringView segment in place using operator/=.
        Path& operator/=(StringView segment);

        /// @brief Append a Mosaic String segment in place using operator/=.
        Path& operator/=(String const& segment);

        /// @brief Join a StringView segment using operator/.
        Path operator/(StringView segment) const;

        /// @brief Equality comparison based on normalized string.
        bool operator==(Path const& other) const;
        bool operator!=(Path const& other) const;

        ComponentIterator begin() const;
        ComponentIterator end() const;
    };
}
