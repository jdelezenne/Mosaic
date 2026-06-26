#pragma once

#include "Mosaic/Builtins/Data/Text.hpp"
#include "Mosaic/Builtins/Decoders/TextBufferCache.hpp"
#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/StringView.hpp"
#include "Mosaic/Data/Decoder.hpp"
#include "Mosaic/Storage/Stream.hpp"

namespace Mosaic
{
    class TextDecoder final : public Data::Decoder
    {
    private:
        static constexpr usize smallFileThreshold = 10ULL * 1024ULL * 1024ULL;
        static constexpr usize defaultChunkSize = 1ULL * 1024ULL * 1024ULL;
        static constexpr usize defaultCacheSize = 32ULL * 1024ULL * 1024ULL;

        UniquePtr<Data::Text> text;
        String content;
        bool isLargeFile = false;
        UniquePtr<TextBufferCache> bufferCache;
        SharedPtr<Stream> fileStream;
        Vector<usize> lineIndex;

        Data::TextEncoding detectEncoding(Vector<uint8> const& data) const;
        void buildLineIndex();
        TextChunk loadChunk(usize chunkIndex);
        StringView getLineFromChunk(usize targetLineIndex) const;
        StringView getLineFromFullContent(usize targetLineIndex) const;

    public:
        ErrorResult<Data::DecoderError> decode() override;

        TypeId getTypeId() const override
        {
            return MOSAIC_TYPE_ID(Data::Text);
        }

        void const* getData() const override
        {
            return getText();
        }

        Data::Text const* getText() const
        {
            return text.get();
        }

        StringView getContent() const
        {
            return StringView(content);
        }

        StringView getLine(usize lineIndex) const;

        StringView getRange(usize offset, usize length) const;

        bool isLargeFileMode() const
        {
            return isLargeFile;
        }

        usize getTotalLines() const
        {
            if (isLargeFile)
            {
                return lineIndex.getCount();
            }
            return text != nullptr ? text->lineCount : 0;
        }

        usize getFileSize() const
        {
            if (isLargeFile && fileStream != nullptr)
            {
                return static_cast<usize>(fileStream->getLength());
            }
            return content.getCount();
        }
    };
}
