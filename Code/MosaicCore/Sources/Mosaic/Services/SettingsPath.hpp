#pragma once

#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"
#include "Mosaic/Storage/Path.hpp"

namespace Mosaic
{
    /// @brief Type-safe settings path similar to std::filesystem::path
    /// Ensures consistent slash-separated paths and provides composability
    class SettingsPath final
    {
    private:
        String path;

        static String normalize(String path);

    public:
        /// @brief Default constructor
        SettingsPath() = default;

        /// @brief Construct from string
        SettingsPath(String const& path);

        /// @brief Construct from const char*
        SettingsPath(const char* path);

        /// @brief Construct from filesystem::path
        SettingsPath(Path const& path);

        /// @brief Construct from multiple components
        SettingsPath(std::initializer_list<String> components);

        /// @brief Get the string representation
        String const& string() const
        {
            return path;
        }

        /// @brief Get C-style string
        const char* asPointer() const
        {
            return path.asPointer();
        }

        /// @brief Check if path is empty
        bool isEmpty() const
        {
            return path.isEmpty();
        }

        /// @brief Clear the path
        void removeAll()
        {
            path.removeAll();
        }

        /// @brief Get parent path
        SettingsPath parent() const
        {
            auto pos = path.lastIndexOf('/');
            if (!pos.hasValue())
            {
                return SettingsPath();
            }

            return SettingsPath(path.substring(0, pos.getValue()));
        }

        /// @brief Get filename (last component)
        String filename() const
        {
            auto pos = path.lastIndexOf('/');
            if (!pos.hasValue())
            {
                return path;
            }

            return path.substring(pos.getValue() + 1);
        }

        /// @brief Get all path components
        Vector<String> components() const;

        /// @brief Append path component
        SettingsPath& operator/=(String const& component)
        {
            if (component.isEmpty())
            {
                return *this;
            }

            String normalized = normalize(component);
            if (normalized.isEmpty())
            {
                return *this;
            }

            if (!path.isEmpty())
            {
                path += '/';
            }
            path += normalized;
            return *this;
        }

        /// @brief Append path component
        SettingsPath& operator/=(SettingsPath const& other)
        {
            return *this /= other.string();
        }

        /// @brief Append path component (copy)
        SettingsPath operator/(String const& component) const
        {
            SettingsPath result(*this);
            result /= component;
            return result;
        }

        /// @brief Append path component (copy)
        SettingsPath operator/(SettingsPath const& other) const
        {
            SettingsPath result(*this);
            result /= other;
            return result;
        }

        /// @brief String conversion
        operator String const&() const
        {
            return path;
        }

        /// @brief Equality comparison
        bool operator==(SettingsPath const& other) const
        {
            return path == other.path;
        }
        bool operator!=(SettingsPath const& other) const
        {
            return path != other.path;
        }
        bool operator==(String const& other) const
        {
            return path == normalize(other);
        }
        bool operator!=(String const& other) const
        {
            return !(*this == other);
        }

        /// @brief Ordering (for containers)
        bool operator<(SettingsPath const& other) const
        {
            return path < other.path;
        }

        /// @brief Check if path starts with prefix
        bool startsWith(SettingsPath const& prefix) const;

        /// @brief Create extension setting path
        static SettingsPath extension(String const& extensionId, String const& settingName)
        {
            return SettingsPath(extensionId) / settingName;
        }
    };

    /// @brief Stream output
    inline std::ostream& operator<<(std::ostream& os, SettingsPath const& path)
    {
        return os << path.string();
    }

    /// @brief Make SettingsPath from components
    template <typename... Args>
    SettingsPath makeSettingsPath(Args&&... args)
    {
        SettingsPath path;
        ((path /= std::forward<Args>(args)), ...);
        return path;
    }
}

namespace std
{
    template <>
    struct hash<Mosaic::SettingsPath>
    {
        size_t operator()(Mosaic::SettingsPath const& path) const
        {
            return std::hash<Mosaic::String>{}(path.string());
        }
    };
}
