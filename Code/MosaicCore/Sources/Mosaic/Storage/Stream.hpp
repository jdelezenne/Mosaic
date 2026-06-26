#pragma once

#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/StringView.hpp"
#include "Mosaic/Core/Types.hpp"
#include "Mosaic/Core/Vector.hpp"

namespace Mosaic
{
    enum class StreamSeekOrigin
    {
        Begin,
        Current,
        End,
    };

    class Stream
    {
    public:
        virtual ~Stream() = default;

        virtual bool canRead() const = 0;
        virtual bool canWrite() const = 0;
        virtual bool canSeek() const = 0;

        virtual usize read(void* buffer, usize size) = 0;
        virtual usize write(void const* buffer, usize size) = 0;

        virtual bool seek(int64 offset, StreamSeekOrigin origin) = 0;

        virtual int64 getPosition() const = 0;

        virtual int64 getLength() const = 0;

        virtual void flush() = 0;

        static inline bool readAll(Stream& stream, Vector<uint8>& out)
        {
            if (!stream.canRead() || !stream.canSeek())
            {
                return false;
            }

            int64 const length = stream.getLength();
            if (length < 0)
            {
                return false;
            }

            out.resize(static_cast<usize>(length));

            stream.seek(0, StreamSeekOrigin::Begin);
            return stream.read(out.asMutablePointer(), out.getCount()) == out.getCount();
        }

        static inline String readAllText(Stream& stream)
        {
            Vector<uint8> bytes;
            if (!Stream::readAll(stream, bytes))
            {
                return {};
            }

            if (bytes.isEmpty())
            {
                return {};
            }

            return String(reinterpret_cast<char const*>(bytes.asPointer()), bytes.getCount());
        }
    };
}
