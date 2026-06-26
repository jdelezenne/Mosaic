#include "Mosaic/Core/UUID.hpp"

#include "Mosaic/Cryptography/SHA1.hpp"

#include <iomanip>
#include <sstream>

namespace Mosaic
{
    namespace
    {
        inline int hexValue(char c)
        {
            if (c >= '0' && c <= '9')
                return c - '0';
            if (c >= 'a' && c <= 'f')
                return 10 + (c - 'a');
            if (c >= 'A' && c <= 'F')
                return 10 + (c - 'A');
            return -1;
        }
    }

    UUID::UUID()
        : data{0}
    {
    }

    UUID::UUID(Bytes const& bytes)
        : data(bytes)
    {
    }

    UUID UUID::fromString(String const& s)
    {
        Bytes out{};

        String hex;
        hex.reserve(32);
        for (char c : s)
        {
            if (c == '-' || c == '{' || c == '}' || c == '(' || c == ')')
                continue;
            hex.pushBack(c);
        }

        if (hex.getCount() != 32)
        {
            return UUID();
        }

        for (int i = 0; i < 16; ++i)
        {
            int hi = hexValue(hex[i * 2]);
            int lo = hexValue(hex[i * 2 + 1]);

            if (hi < 0 || lo < 0)
            {
                return UUID();
            }

            out[i] = static_cast<uint8>((hi << 4) | lo);
        }

        return UUID(out);
    }

    String UUID::toString() const
    {
        std::ostringstream oss;
        oss << std::hex << std::setfill('0');
        for (int i = 0; i < 16; ++i)
        {
            oss << std::setw(2) << static_cast<int>(data[i]);
            if (i == 3 || i == 5 || i == 7 || i == 9)
            {
                oss << "-";
            }
        }
        return oss.str();
    }

    bool UUID::isNil() const
    {
        for (uint8 b : data)
        {
            if (b != 0)
                return false;
        }
        return true;
    }

    UUID UUID::fromSHA1(String const& name)
    {
        auto sha = SHA1::compute(name);
        Bytes out{};

        for (int i = 0; i < 16; ++i)
        {
            out[i] = sha[i];
        }
        out[6] = static_cast<uint8>((out[6] & 0x0F) | 0x50);
        out[8] = static_cast<uint8>((out[8] & 0x3F) | 0x80);
        return UUID(out);
    }
}
