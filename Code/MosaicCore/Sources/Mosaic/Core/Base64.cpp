#include "Mosaic/Core/Base64.hpp"

namespace Mosaic
{
    namespace
    {
        static char const* kBase64Table = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        static uint8 const kInvalid = 0xFF;

        inline uint8 decodeChar(unsigned char c)
        {
            if (c >= 'A' && c <= 'Z')
                return static_cast<uint8>(c - 'A');
            if (c >= 'a' && c <= 'z')
                return static_cast<uint8>(c - 'a' + 26);
            if (c >= '0' && c <= '9')
                return static_cast<uint8>(c - '0' + 52);
            if (c == '+')
                return 62;
            if (c == '/')
                return 63;
            return kInvalid;
        }
    }

    String Base64::encode(StringView data)
    {
        String out;
        unsigned char a3[3];
        unsigned char a4[4];
        usize i = 0;
        for (char ch : data)
        {
            a3[i++] = static_cast<unsigned char>(ch);
            if (i == 3)
            {
                a4[0] = (a3[0] & 0xfc) >> 2;
                a4[1] = ((a3[0] & 0x03) << 4) + ((a3[1] & 0xf0) >> 4);
                a4[2] = ((a3[1] & 0x0f) << 2) + ((a3[2] & 0xc0) >> 6);
                a4[3] = (a3[2] & 0x3f);
                out += kBase64Table[a4[0]];
                out += kBase64Table[a4[1]];
                out += kBase64Table[a4[2]];
                out += kBase64Table[a4[3]];
                i = 0;
            }
        }

        if (i)
        {
            for (usize j = i; j < 3; ++j)
            {
                a3[j] = 0;
            }
            a4[0] = (a3[0] & 0xfc) >> 2;
            a4[1] = ((a3[0] & 0x03) << 4) + ((a3[1] & 0xf0) >> 4);
            a4[2] = ((a3[1] & 0x0f) << 2) + ((a3[2] & 0xc0) >> 6);
            a4[3] = (a3[2] & 0x3f);
            out += kBase64Table[a4[0]];
            out += kBase64Table[a4[1]];
            if (i > 1)
                out += kBase64Table[a4[2]];
            else
                out += '=';
            if (i > 2)
                out += kBase64Table[a4[3]];
            else
                out += '=';
        }
        return out;
    }

    String Base64::encode(Vector<uint8> const& bytes)
    {
        String out;
        unsigned char a3[3];
        unsigned char a4[4];
        usize i = 0;
        for (uint8 byte : bytes)
        {
            a3[i++] = byte;
            if (i == 3)
            {
                a4[0] = (a3[0] & 0xfc) >> 2;
                a4[1] = ((a3[0] & 0x03) << 4) + ((a3[1] & 0xf0) >> 4);
                a4[2] = ((a3[1] & 0x0f) << 2) + ((a3[2] & 0xc0) >> 6);
                a4[3] = (a3[2] & 0x3f);
                out += kBase64Table[a4[0]];
                out += kBase64Table[a4[1]];
                out += kBase64Table[a4[2]];
                out += kBase64Table[a4[3]];
                i = 0;
            }
        }

        if (i)
        {
            for (usize j = i; j < 3; ++j)
            {
                a3[j] = 0;
            }
            a4[0] = (a3[0] & 0xfc) >> 2;
            a4[1] = ((a3[0] & 0x03) << 4) + ((a3[1] & 0xf0) >> 4);
            a4[2] = ((a3[1] & 0x0f) << 2) + ((a3[2] & 0xc0) >> 6);
            a4[3] = (a3[2] & 0x3f);
            out += kBase64Table[a4[0]];
            out += kBase64Table[a4[1]];
            if (i > 1)
                out += kBase64Table[a4[2]];
            else
                out += '=';
            if (i > 2)
                out += kBase64Table[a4[3]];
            else
                out += '=';
        }
        return out;
    }

    bool Base64::decode(StringView b64, Vector<uint8>& outBytes)
    {
        outBytes.removeAll();
        uint8 quartet[4];
        int q = 0;
        int padInBlock = 0;

        auto flush = [&]()
        {
            if (q != 4)
            {
                return;
            }
            uint8 a0 = quartet[0];
            uint8 a1 = quartet[1];
            uint8 a2 = quartet[2];
            uint8 a3 = quartet[3];

            uint8 b0 = static_cast<uint8>((a0 << 2) | ((a1 & 0x30) >> 4));
            uint8 b1 = static_cast<uint8>(((a1 & 0x0F) << 4) | ((a2 & 0x3C) >> 2));
            uint8 b2 = static_cast<uint8>(((a2 & 0x03) << 6) | a3);

            outBytes.append(b0);
            if (padInBlock <= 1)
            {
                outBytes.append(b1);
            }

            if (padInBlock == 0)
            {
                outBytes.append(b2);
            }
            q = 0;
            padInBlock = 0;
        };

        for (char ch : b64)
        {
            if (ch == '=')
            {
                quartet[q++] = 0;
                padInBlock++;
            }
            else
            {
                uint8 d = decodeChar(static_cast<unsigned char>(ch));
                if (d == kInvalid)
                {
                    continue; // skip whitespace/invalid
                }
                quartet[q++] = d;
            }

            if (q == 4)
            {
                flush();
            }
        }
        return true;
    }
}
