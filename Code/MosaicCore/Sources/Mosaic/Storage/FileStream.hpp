#pragma once

#include "Mosaic/Storage/Path.hpp"
#include "Mosaic/Storage/Stream.hpp"

#include <fstream>

namespace Mosaic
{
    enum class FileMode
    {
        Read,
        Write,
        ReadWrite,
        Append,
        Truncate,
    };

    class FileStream final : public Stream
    {
    private:
        std::fstream file;
        bool readable = false;
        bool writable = false;

    public:
        FileStream() = default;
        ~FileStream() override;

        FileStream(FileStream&& other) noexcept
            : file(std::move(other.file))
            , readable(other.readable)
            , writable(other.writable)
        {
            other.readable = false;
            other.writable = false;
        }

        FileStream& operator=(FileStream&& other) noexcept
        {
            if (this != &other)
            {
                close();

                file = std::move(other.file);
                readable = other.readable;
                writable = other.writable;
                other.readable = false;
                other.writable = false;
            }

            return *this;
        }

        FileStream(FileStream const&) = delete;
        FileStream& operator=(FileStream const&) = delete;

        static FileStream make(Path const& path, FileMode mode = FileMode::Read)
        {
            FileStream result;
            result.open(path, mode);
            return result;
        }

        bool open(Path const& path, FileMode mode = FileMode::Read);
        void close();

        bool isOpened() const
        {
            return file.is_open();
        }

        bool canRead() const override;
        bool canWrite() const override;
        bool canSeek() const override;

        usize read(void* buffer, usize size) override;
        usize write(void const* buffer, usize size) override;
        bool seek(int64 offset, StreamSeekOrigin origin) override;
        int64 getPosition() const override;
        int64 getLength() const override;
        void flush() override;
    };
}
