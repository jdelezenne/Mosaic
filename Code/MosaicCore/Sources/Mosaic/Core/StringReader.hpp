#pragma once

#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/StringView.hpp"
#include "Mosaic/Core/Types.hpp"

namespace Mosaic
{
    class StringReader final
    {
    private:
        StringView buffer;
        usize position = 0;

    public:
        explicit StringReader(StringView view)
            : buffer(view)
        {
        }

        explicit StringReader(String const& text)
            : buffer(text)
        {
        }

        bool eof() const
        {
            return position >= buffer.getCount();
        }

        char peek() const
        {
            return eof() ? '\0' : buffer[position];
        }

        char get()
        {
            if (eof())
            {
                return '\0';
            }

            return buffer[position++];
        }

        StringView remainingView() const
        {
            return buffer.substring(position);
        }

        bool readLine(String& out)
        {
            if (eof())
            {
                out.removeAll();
                return false;
            }

            usize start = position;
            while (!eof())
            {
                char c = buffer[position++];
                if (c == '\n' || c == '\r')
                {
                    usize end = position - 1;

                    if (!eof())
                    {
                        char next = buffer[position];
                        if ((c == '\r' && next == '\n') || (c == '\n' && next == '\r'))
                        {
                            position++;
                        }
                    }
                    out = buffer.substring(start, end - start);
                    return true;
                }
            }

            out = buffer.substring(start);
            return true;
        }
    };
}


