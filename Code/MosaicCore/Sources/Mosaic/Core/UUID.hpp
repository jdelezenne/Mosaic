#pragma once

#include "Mosaic/Core/Array.hpp"
#include "Mosaic/Core/String.hpp"

namespace Mosaic
{
    class UUID final
    {
    public:
        using Bytes = Array<uint8, 16>;

    private:
        Bytes data;

    public:
        UUID();
        explicit UUID(Bytes const& bytes);

        static UUID fromString(String const& s);
        String toString() const;

        Bytes const& bytes() const
        {
            return data;
        }

        bool isNil() const;

        static UUID fromSHA1(String const& name);

        bool operator==(UUID const& other) const
        {
            return data == other.data;
        }

        bool operator!=(UUID const& other) const
        {
            return !(*this == other);
        }
    };
}

namespace std
{
    template <>
    struct hash<Mosaic::UUID>
    {
        size_t operator()(Mosaic::UUID const& value) const noexcept
        {
            size_t hashValue = 1469598103934665603ull;  // FNV-1a 64-bit offset basis
            for (auto byte : value.bytes())
            {
                hashValue ^= static_cast<size_t>(byte);
                hashValue *= 1099511628211ull;  // FNV prime
            }

            return hashValue;
        }
    };
}
