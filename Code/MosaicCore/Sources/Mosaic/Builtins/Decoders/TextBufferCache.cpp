#include "TextBufferCache.hpp"

#include "Mosaic/Core/Logging.hpp"

namespace Mosaic
{
    TextBufferCache::TextBufferCache(usize chunkSizeBytes, usize maxCacheSizeBytes)
        : maxCacheSize(maxCacheSizeBytes)
        , chunkSize(chunkSizeBytes)
    {
    }

    void TextBufferCache::evictLRU()
    {
        if (cache.isEmpty())
        {
            return;
        }

        auto oldestIt = cache.begin();
        usize oldestTime = oldestIt->second.lastAccessTime;

        for (auto it = cache.begin(); it != cache.end(); ++it)
        {
            if (it->second.lastAccessTime < oldestTime)
            {
                oldestTime = it->second.lastAccessTime;
                oldestIt = it;
            }
        }

        currentCacheSize -= oldestIt->second.chunk.content.getCount();
        cache.remove(oldestIt);
    }

    void TextBufferCache::updateAccessTime(usize chunkIndex)
    {
        auto it = cache.find(chunkIndex);
        if (it != cache.end())
        {
            it->second.lastAccessTime = ++accessCounter;
        }
    }

    bool TextBufferCache::hasChunk(usize chunkIndex) const
    {
        return cache.contains(chunkIndex);
    }

    TextChunk const* TextBufferCache::getChunk(usize chunkIndex)
    {
        auto it = cache.find(chunkIndex);
        if (it == cache.end())
        {
            return nullptr;
        }

        updateAccessTime(chunkIndex);
        return &it->second.chunk;
    }

    void TextBufferCache::addChunk(usize chunkIndex, TextChunk chunk)
    {
        usize const chunkMemory = chunk.content.getCount();

        while (currentCacheSize + chunkMemory > maxCacheSize && !cache.isEmpty())
        {
            evictLRU();
        }

        if (currentCacheSize + chunkMemory > maxCacheSize)
        {
            MOSAIC_LOG_WARNING("TextDecoder", "Chunk too large for cache: {} bytes", chunkMemory);
            return;
        }

        CacheEntry entry;
        entry.chunk = std::move(chunk);
        entry.lastAccessTime = ++accessCounter;

        cache[chunkIndex] = std::move(entry);
        currentCacheSize += chunkMemory;
    }

    void TextBufferCache::clear()
    {
        cache.removeAll();
        currentCacheSize = 0;
        accessCounter = 0;
    }
}
