#pragma once

#include "Mosaic/Core/HashMap.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"

namespace Mosaic
{
    struct TextChunk final
    {
        usize offset = 0;
        usize length = 0;
        String content;
        usize lineStart = 0;
        usize lineCount = 0;
        Vector<usize> lineOffsets;
    };

    class TextBufferCache final
    {
    private:
        struct CacheEntry final
        {
            TextChunk chunk;
            usize lastAccessTime = 0;
        };

        HashMap<usize, CacheEntry> cache;
        usize maxCacheSize = 0;
        usize currentCacheSize = 0;
        usize accessCounter = 0;
        usize chunkSize = 0;

        void evictLRU();
        void updateAccessTime(usize chunkIndex);

    public:
        explicit TextBufferCache(usize chunkSizeBytes, usize maxCacheSizeBytes);

        bool hasChunk(usize chunkIndex) const;
        TextChunk const* getChunk(usize chunkIndex);
        void addChunk(usize chunkIndex, TextChunk chunk);
        void clear();

        usize getChunkSize() const
        {
            return chunkSize;
        }

        usize getChunkCount() const
        {
            return cache.getCount();
        }

        usize getCacheMemoryUsage() const
        {
            return currentCacheSize;
        }

        usize calculateChunkIndex(usize offset) const
        {
            return offset / chunkSize;
        }
    };
}

