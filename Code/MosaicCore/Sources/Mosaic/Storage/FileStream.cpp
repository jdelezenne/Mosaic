#include "Mosaic/Storage/FileStream.hpp"

namespace Mosaic
{
    namespace
    {
        std::ios::openmode convertMode(FileMode mode)
        {
            switch (mode)
            {
                case FileMode::Read:
                    return std::ios::in | std::ios::binary;
                case FileMode::Write:
                    return std::ios::out | std::ios::binary | std::ios::trunc;
                case FileMode::ReadWrite:
                    return std::ios::in | std::ios::out | std::ios::binary;
                case FileMode::Append:
                    return std::ios::out | std::ios::binary | std::ios::app;
                case FileMode::Truncate:
                    return std::ios::out | std::ios::binary | std::ios::trunc;
                default:
                    return std::ios::in | std::ios::binary;
            }
        }
    }

    FileStream::~FileStream()
    {
        close();
    }

    bool FileStream::open(Path const& path, FileMode mode)
    {
        close();

        file.open(path.string().asPointer(), convertMode(mode));
        if (!file.is_open())
        {
            readable = writable = false;
            return false;
        }

        readable = (mode == FileMode::Read || mode == FileMode::ReadWrite);
        writable = (mode == FileMode::Write || mode == FileMode::Append || mode == FileMode::Truncate || mode == FileMode::ReadWrite);
        return true;
    }

    void FileStream::close()
    {
        if (file.is_open())
        {
            file.close();
        }

        readable = false;
        writable = false;
    }

    bool FileStream::canRead() const
    {
        return readable;
    }

    bool FileStream::canWrite() const
    {
        return writable;
    }

    bool FileStream::canSeek() const
    {
        return file.is_open();
    }

    size_t FileStream::read(void* buffer, size_t size)
    {
        if (!file.is_open() || !readable || size == 0)
        {
            return 0;
        }

        file.read(reinterpret_cast<char*>(buffer), static_cast<std::streamsize>(size));
        return static_cast<size_t>(file.gcount());
    }

    size_t FileStream::write(void const* buffer, size_t size)
    {
        if (!file.is_open() || !writable || size == 0)
        {
            return 0;
        }

        file.write(reinterpret_cast<char const*>(buffer), static_cast<std::streamsize>(size));
        return file.fail() ? 0 : size;
    }

    bool FileStream::seek(int64 offset, StreamSeekOrigin origin)
    {
        if (!file.is_open())
        {
            return false;
        }

        std::ios_base::seekdir dir = std::ios_base::beg;
        switch (origin)
        {
            case StreamSeekOrigin::Begin:
                dir = std::ios_base::beg;
                break;
            case StreamSeekOrigin::Current:
                dir = std::ios_base::cur;
                break;
            case StreamSeekOrigin::End:
                dir = std::ios_base::end;
                break;
        }

        file.clear();
        file.seekg(static_cast<std::streamoff>(offset), dir);
        file.seekp(static_cast<std::streamoff>(offset), dir);
        return !file.fail();
    }

    int64 FileStream::getPosition() const
    {
        if (!file.is_open())
        {
            return -1;
        }

        auto pos = const_cast<std::fstream&>(file).tellg();
        if (pos == static_cast<std::streampos>(-1))
        {
            return -1;
        }

        return static_cast<int64>(pos);
    }

    int64 FileStream::getLength() const
    {
        if (!file.is_open())
        {
            return -1;
        }

        auto& stream = const_cast<std::fstream&>(file);
        auto position = stream.tellg();
        stream.seekg(0, std::ios_base::end);

        auto end = stream.tellg();
        stream.seekg(position, std::ios_base::beg);

        if (end == static_cast<std::streampos>(-1))
        {
            return -1;
        }

        return static_cast<int64>(end);
    }

    void FileStream::flush()
    {
        if (file.is_open())
        {
            file.flush();
        }
    }
}
