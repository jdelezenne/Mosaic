#include "Mosaic/Services/SettingsPath.hpp"

#include "Mosaic/Core/Assert.hpp"

#include <initializer_list>

namespace Mosaic
{
    String SettingsPath::normalize(String path)
    {
        // Backslashes are invalid - settings paths must use forward slashes only
        if (path.findLast('\\') != String::InvalidIndex)
        {
            MOSAIC_ASSERT_ALWAYS("Settings paths cannot contain backslashes");
            return {};
        }

        // Remove duplicate slashes
        auto pos = path.findFirst("//");
        while (pos != String::InvalidIndex)
        {
            path.removeRange(pos, 1);
            pos = path.findFirst("//", pos);
        }

        // Remove leading slash (settings paths are relative)
        if (!path.isEmpty() && path[0] == '/')
        {
            path.removeRange(0, 1);
        }

        // Remove trailing slash
        if (!path.isEmpty() && path.back() == '/')
        {
            path.removeLast();
        }

        return path;
    }

    SettingsPath::SettingsPath(String const& path)
        : path(normalize(path))
    {
    }

    SettingsPath::SettingsPath(const char* path)
        : path(normalize(String(path)))
    {
    }

    SettingsPath::SettingsPath(Path const& path)
        : path(normalize(path.string()))
    {
    }

    SettingsPath::SettingsPath(std::initializer_list<String> components)
    {
        for (auto const& component : components)
        {
            *this /= component;
        }
    }

    Vector<String> SettingsPath::components() const
    {
        Vector<String> result;
        if (path.isEmpty())
        {
            return result;
        }

        String::size_type start = 0;
        String::size_type pos = 0;

        while ((pos = path.findFirst('/', start)) != String::InvalidIndex)
        {
            if (pos > start)
            {
                result.append(path.substring(start, pos - start));
            }

            start = pos + 1;
        }

        if (start < path.getCount())
        {
            result.append(path.substring(start));
        }

        return result;
    }

    bool SettingsPath::startsWith(SettingsPath const& prefix) const
    {
        String const& prefixStr = prefix.string();

        if (prefixStr.isEmpty())
        {
            return true;
        }

        if (path.getCount() < prefixStr.getCount())
        {
            return false;
        }

        bool matches = path.substring(0, prefixStr.getCount()) == prefixStr;

        if (!matches)
        {
            return false;
        }

        // Ensure we match complete components
        if (path.getCount() == prefixStr.getCount())
        {
            return true;
        }

        return path[prefixStr.getCount()] == '/';
    }
}
