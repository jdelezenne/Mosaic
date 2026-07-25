#include "Mosaic/Storage/Path.hpp"

#include <algorithm>
#include <filesystem>

namespace Mosaic
{
    Path::Path() = default;

    Path::Path(char const* path)
        : pathString(path != nullptr ? path : "")
    {
    }

    Path::Path(String path)
        : pathString(std::move(path))
    {
    }

    String const& Path::string() const
    {
        return pathString;
    }

    bool Path::isAbsolute() const
    {
        std::filesystem::path const path{std::string(pathString)};
        return path.is_absolute();
    }

    bool Path::hasExtension() const
    {
        std::filesystem::path const path{std::string(pathString)};
        return path.has_extension();
    }

    Path Path::lexicallyNormal() const
    {
        String normalized = pathString;
        std::replace(normalized.begin(), normalized.end(), '\\', '/');
        std::filesystem::path const path{std::string(normalized)};
        return Path(path.lexically_normal().string());
    }

    String Path::filename() const
    {
        if (pathString.isEmpty())
        {
            return "";
        }

        std::filesystem::path const path{std::string(pathString)};
        return path.filename().string();
    }

    String Path::extension() const
    {
        String const fileName = filename();
        auto const dot = fileName.findLast('.');
        if (dot == String::InvalidIndex || dot == 0)
        {
            return "";
        }

        return fileName.substring(dot + 1);
    }

    String Path::stem() const
    {
        String const fileName = filename();
        auto const dot = fileName.findLast('.');
        if (dot == String::InvalidIndex || dot == 0)
        {
            return fileName;
        }

        return fileName.substring(0, dot);
    }

    Path Path::parentPath() const
    {
        std::filesystem::path const path{std::string(pathString)};
        return Path(path.parent_path().string());
    }

    bool Path::hasParentPath() const
    {
        std::filesystem::path const path{std::string(pathString)};
        return !path.parent_path().empty();
    }

    Path Path::rootPath() const
    {
        std::filesystem::path const path{std::string(pathString)};
        return Path(path.root_path().string());
    }

    Path Path::relativePath() const
    {
        std::filesystem::path p{std::string(pathString)};
        std::filesystem::path rel = p.relative_path();
        return Path(rel.string());
    }

    Path Path::relative(Path const& base) const
    {
        std::error_code errorCode;
        std::filesystem::path const p{std::string(pathString)};
        std::filesystem::path const b{std::string(base.string())};
        std::filesystem::path rel = std::filesystem::relative(p, b, errorCode);
        if (errorCode.value() != 0)
        {
            return *this;
        }
        return Path(rel.string());
    }

    Path Path::replaceExtension(StringView newExtension) const
    {
        std::filesystem::path p{std::string(pathString)};
        if (newExtension.isEmpty())
        {
            p.replace_extension();
        }
        else
        {
            String ext(".");
            ext += newExtension;
            p.replace_extension(std::string(ext));
        }
        return Path(p.string());
    }

    Path Path::toNativeSeparators() const
    {
        std::filesystem::path const p{std::string(pathString)};
        return Path(p.string());
    }

    Path Path::makePreferred() const
    {
        String normalized = pathString;
        std::replace(normalized.begin(), normalized.end(), '\\', '/');
        return Path(normalized);
    }

    Path Path::join(String const& segment) const
    {
        std::filesystem::path const path{std::string(pathString)};
        return Path((path / std::string(segment)).string());
    }

    Path Path::operator/(Path const& segment) const
    {
        return join(segment.string());
    }

    Path Path::operator/(char const* segment) const
    {
        return join(String(segment));
    }

    Path Path::operator/(StringView segment) const
    {
        return join(String(segment));
    }

    Path Path::operator/(String const& segment) const
    {
        return join(segment);
    }

    Path& Path::operator/=(Path const& segment)
    {
        *this = (*this / segment);
        return *this;
    }

    Path& Path::operator/=(char const* segment)
    {
        *this = (*this / segment);
        return *this;
    }

    Path& Path::operator/=(StringView segment)
    {
        *this = (*this / String(segment));
        return *this;
    }

    Path& Path::operator/=(String const& segment)
    {
        *this = (*this / segment);
        return *this;
    }

    bool Path::operator==(Path const& other) const
    {
        return Path(pathString).lexicallyNormal().string() == Path(other.pathString).lexicallyNormal().string();
    }

    bool Path::operator!=(Path const& other) const
    {
        return !(*this == other);
    }

    // Iteration over path components, using '/' and '\\' as separators
    void Path::ComponentIterator::advanceFrom(size_t fromPos)
    {
        if (fromPos >= source.getCount())
        {
            atEnd = true;
            currentStart = source.getCount();
            currentLen = 0;
            return;
        }

        // Skip leading separators
        size_t i = fromPos;
        while (i < source.getCount() && (source.getAt(i) == '/' || source.getAt(i) == '\\'))
        {
            ++i;
        }

        if (i >= source.getCount())
        {
            atEnd = true;
            currentStart = source.getCount();
            currentLen = 0;
            return;
        }

        currentStart = i;
        // Find next separator
        while (i < source.getCount() && (source.getAt(i) != '/' && source.getAt(i) != '\\'))
        {
            ++i;
        }
        currentLen = i - currentStart;
        atEnd = false;
    }

    Path::ComponentIterator::ComponentIterator(String src, bool toEnd)
        : source(std::move(src))
    {
        if (toEnd)
        {
            atEnd = true;
            currentStart = source.getCount();
            currentLen = 0;
        }
        else
        {
            advanceFrom(0);
        }
    }

    Path Path::ComponentIterator::operator*() const
    {
        if (atEnd)
        {
            return Path();
        }
        return Path(source.substring(currentStart, currentLen));
    }

    Path::ComponentIterator& Path::ComponentIterator::operator++()
    {
        if (!atEnd)
        {
            advanceFrom(currentStart + currentLen + 1);
        }
        return *this;
    }

    Path::ComponentIterator Path::ComponentIterator::operator++(int)
    {
        ComponentIterator temp = *this;
        ++(*this);
        return temp;
    }

    bool Path::ComponentIterator::operator==(ComponentIterator const& other) const
    {
        if (atEnd && other.atEnd)
        {
            return true;
        }
        return currentStart == other.currentStart && currentLen == other.currentLen && source == other.source;
    }

    bool Path::ComponentIterator::operator!=(ComponentIterator const& other) const
    {
        return !(*this == other);
    }

    Path::ComponentIterator Path::begin() const
    {
        return ComponentIterator(pathString, false);
    }

    Path::ComponentIterator Path::end() const
    {
        return ComponentIterator(pathString, true);
    }
}
