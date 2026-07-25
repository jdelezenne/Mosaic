#include "TextDecoder.hpp"

namespace Mosaic
{
    Data::TextEncoding TextDecoder::detectEncoding(Vector<uint8> const& data) const
    {
        Data::TextEncoding encoding;
        encoding.type = Data::TextEncodingType::UTF8;
        encoding.hasBOM = false;

        if (data.isEmpty())
        {
            return encoding;
        }

        if (data.getCount() >= 3 && data[0] == 0xEF && data[1] == 0xBB && data[2] == 0xBF)
        {
            encoding.type = Data::TextEncodingType::UTF8;
            encoding.hasBOM = true;
            return encoding;
        }

        if (data.getCount() >= 2)
        {
            if (data[0] == 0xFF && data[1] == 0xFE)
            {
                if (data.getCount() >= 4 && data[2] == 0x00 && data[3] == 0x00)
                {
                    encoding.type = Data::TextEncodingType::UTF32LE;
                }
                else
                {
                    encoding.type = Data::TextEncodingType::UTF16LE;
                }
                encoding.hasBOM = true;
                return encoding;
            }

            if (data[0] == 0xFE && data[1] == 0xFF)
            {
                encoding.type = Data::TextEncodingType::UTF16BE;
                encoding.hasBOM = true;
                return encoding;
            }
        }

        if (data.getCount() >= 4)
        {
            if (data[0] == 0x00 && data[1] == 0x00 && data[2] == 0xFE && data[3] == 0xFF)
            {
                encoding.type = Data::TextEncodingType::UTF32BE;
                encoding.hasBOM = true;
                return encoding;
            }
        }

        bool isAscii = true;
        for (uint8 byte : data)
        {
            if (byte > 127)
            {
                isAscii = false;
                break;
            }
        }

        if (isAscii)
        {
            encoding.type = Data::TextEncodingType::ASCII;
            return encoding;
        }

        encoding.type = Data::TextEncodingType::UTF8;
        return encoding;
    }

    ErrorResult<Data::DecoderError> TextDecoder::decode()
    {
        auto& source = getSource();
        if (!source.stream || !source.stream->canRead())
        {
            return Data::DecoderError::InvalidData;
        }

        int64 const length = source.stream->getLength();
        if (length < 0)
        {
            return Data::DecoderError::InvalidData;
        }

        usize const fileSize = static_cast<usize>(length);
        isLargeFile = fileSize > smallFileThreshold;

        Vector<uint8> buffer;

        if (isLargeFile)
        {
            fileStream = source.stream;
            buffer.resize(std::min(fileSize, static_cast<usize>(8192)));
            usize const bytesRead = source.stream->read(buffer.asMutablePointer(), buffer.getCount());
            buffer.resize(bytesRead);
        }
        else if (length > 0)
        {
            buffer.resize(fileSize);
            usize const bytesRead = source.stream->read(buffer.asMutablePointer(), buffer.getCount());
            if (bytesRead != buffer.getCount())
            {
                buffer.resize(bytesRead);
            }
        }

        text = Mosaic::makeUnique<Data::Text>();
        text->encoding = detectEncoding(buffer);

        usize startOffset = 0;
        if (text->encoding.hasBOM)
        {
            switch (text->encoding.type)
            {
                case Data::TextEncodingType::UTF8:
                    startOffset = 3;
                    break;
                case Data::TextEncodingType::UTF16LE:
                case Data::TextEncodingType::UTF16BE:
                    startOffset = 2;
                    break;
                case Data::TextEncodingType::UTF32LE:
                case Data::TextEncodingType::UTF32BE:
                    startOffset = 4;
                    break;
                default:
                    break;
            }
        }

        if (isLargeFile)
        {
            text->length = fileSize;
            bufferCache = Mosaic::makeUnique<TextBufferCache>(defaultChunkSize, defaultCacheSize);
            buildLineIndex();
        }
        else
        {
            if (startOffset < buffer.getCount())
            {
                content = String(reinterpret_cast<char const*>(buffer.asPointer() + startOffset), buffer.getCount() - startOffset);
            }

            text->length = content.getCount();

            usize lines = 0;
            for (char c : content)
            {
                if (c == '\n')
                {
                    ++lines;
                }
            }

            if (!content.isEmpty() && content.back() != '\n')
            {
                ++lines;
            }

            text->lineCount = lines;
        }

        return makeSuccess<Data::DecoderError>();
    }

    void TextDecoder::buildLineIndex()
    {
        if (!fileStream || !isLargeFile)
        {
            return;
        }

        int64 const originalPos = fileStream->getPosition();
        fileStream->seek(0, StreamSeekOrigin::Begin);

        lineIndex.removeAll();
        lineIndex.append(0);

        constexpr usize scanBufferSize = 64ULL * 1024ULL;
        Vector<uint8> scanBuffer;
        scanBuffer.resize(scanBufferSize);

        usize currentOffset = 0;
        usize bytesRead = 0;

        while ((bytesRead = fileStream->read(scanBuffer.asMutablePointer(), scanBufferSize)) > 0)
        {
            for (usize i = 0; i < bytesRead; ++i)
            {
                if (scanBuffer[i] == '\n')
                {
                    lineIndex.append(currentOffset + i + 1);
                }
            }
            currentOffset += bytesRead;
        }

        if (text != nullptr)
        {
            text->lineCount = lineIndex.getCount();
        }

        fileStream->seek(originalPos, StreamSeekOrigin::Begin);
    }

    TextChunk TextDecoder::loadChunk(usize chunkIndex)
    {
        TextChunk chunk;

        if (!fileStream || !bufferCache)
        {
            return chunk;
        }

        usize const chunkSize = bufferCache->getChunkSize();
        chunk.offset = chunkIndex * chunkSize;
        chunk.length = std::min(chunkSize, getFileSize() - chunk.offset);

        if (chunk.length == 0)
        {
            return chunk;
        }

        Vector<uint8> buffer;
        buffer.resize(chunk.length);

        int64 const originalPos = fileStream->getPosition();
        fileStream->seek(static_cast<int64>(chunk.offset), StreamSeekOrigin::Begin);
        usize const bytesRead = fileStream->read(buffer.asMutablePointer(), chunk.length);
        fileStream->seek(originalPos, StreamSeekOrigin::Begin);

        if (bytesRead > 0)
        {
            chunk.content = String(reinterpret_cast<char const*>(buffer.asPointer()), bytesRead);
            chunk.length = bytesRead;
        }

        return chunk;
    }

    StringView TextDecoder::getLineFromChunk(usize targetLineIndex) const
    {
        if (targetLineIndex >= lineIndex.getCount() || !bufferCache)
        {
            return StringView();
        }

        usize const lineStart = lineIndex[targetLineIndex];
        usize const lineEnd = (targetLineIndex + 1 < lineIndex.getCount()) ? lineIndex[targetLineIndex + 1] : getFileSize();

        usize const chunkIndex = bufferCache->calculateChunkIndex(lineStart);
        TextChunk const* chunk = bufferCache->getChunk(chunkIndex);

        if (chunk == nullptr)
        {
            TextChunk newChunk = const_cast<TextDecoder*>(this)->loadChunk(chunkIndex);
            const_cast<TextDecoder*>(this)->bufferCache->addChunk(chunkIndex, std::move(newChunk));
            chunk = bufferCache->getChunk(chunkIndex);
        }

        if (chunk == nullptr || chunk->content.isEmpty())
        {
            return StringView();
        }

        usize const offsetInChunk = lineStart - chunk->offset;
        usize const lengthInChunk = std::min(lineEnd - lineStart, chunk->content.getCount() - offsetInChunk);

        if (offsetInChunk >= chunk->content.getCount())
        {
            return StringView();
        }

        StringView line = StringView(chunk->content).substring(offsetInChunk, lengthInChunk);

        if (!line.isEmpty() && line.back() == '\n')
        {
            line = line.substring(0, line.getCount() - 1);
        }
        if (!line.isEmpty() && line.back() == '\r')
        {
            line = line.substring(0, line.getCount() - 1);
        }

        return line;
    }

    StringView TextDecoder::getLineFromFullContent(usize targetLineIndex) const
    {
        usize currentLine = 0;
        usize lineStart = 0;

        for (usize i = 0; i < content.getCount(); ++i)
        {
            if (content[i] == '\n')
            {
                if (currentLine == targetLineIndex)
                {
                    return StringView(content).substring(lineStart, i - lineStart);
                }
                currentLine++;
                lineStart = i + 1;
            }
        }

        if (currentLine == targetLineIndex && lineStart < content.getCount())
        {
            return StringView(content).substring(lineStart);
        }

        return StringView();
    }

    StringView TextDecoder::getLine(usize targetLineIndex) const
    {
        if (isLargeFile)
        {
            return getLineFromChunk(targetLineIndex);
        }
        return getLineFromFullContent(targetLineIndex);
    }

    StringView TextDecoder::getRange(usize offset, usize length) const
    {
        if (offset >= content.getCount())
        {
            return StringView();
        }

        usize actualLength = length;
        if (offset + length > content.getCount())
        {
            actualLength = content.getCount() - offset;
        }

        return StringView(content).substring(offset, actualLength);
    }
}
