#pragma once

#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Core/TypeInfo/AttributeDescriptor.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Data/DataErrors.hpp"
#include "Mosaic/Data/DataHandle.hpp"
#include "Mosaic/Data/DataSource.hpp"
#include "Mosaic/Data/DataType.hpp"
#include "Mosaic/Data/Decoder.hpp"
#include "Mosaic/Data/Encoder.hpp"
#include "Mosaic/Data/EncodingOptions.hpp"
#include "Mosaic/Data/LocatorSource.hpp"
#include "Mosaic/Services/Service.hpp"
#include "Mosaic/Storage/Stream.hpp"

namespace Mosaic
{
    class SettingsService;
}

namespace Mosaic::Data
{
    class DataService final : public Service
    {
    public:
        using StreamId = uint64;
        using DecoderId = uint64;
        using ResourceId = uint64;

    private:
        SettingsService& settingsService;

        bool initialized = false;
        // Encoding option definitions registry (service-scoped)
        EncodingOptionRegistry encodingOptions;

        Vector<DecoderInfo> decoderInfos;
        Vector<EncoderInfo> encoderInfos;

        // Registered data types
        Vector<TypeId> dataTypes;

        // Decoded data handle store
        uint64 nextHandleId = 1;
        HashMap<uint64, DataHandle> handleStore;

        // Locator registry
        uint64 nextLocatorId = 1;
        Vector<LocatorSource> locatorTable;

        // New stream/decoder registries
        uint64 nextStreamId = 1;
        uint64 nextDecoderInstanceId = 1;
        uint64 nextResourceId = 1;

        // Strongly-typed keys to avoid stringly-typed identifiers
        struct StreamKey final
        {
            ResourceKind kind{};
            // File
            String filePath;
            // Url
            String url;
            // Archive
            uint64 archiveBaseResourceId = 0;
            String archiveEntryPath;
            // Disk
            int64 diskPartitionIndex = -1;
            String diskPartitionGuid;
            String diskVolumeLabel;
            String diskFileSystemPath;

            bool operator==(StreamKey const& other) const
            {
                return kind == other.kind &&
                       filePath == other.filePath &&
                       url == other.url &&
                       archiveBaseResourceId == other.archiveBaseResourceId &&
                       archiveEntryPath == other.archiveEntryPath &&
                       diskPartitionIndex == other.diskPartitionIndex &&
                       diskPartitionGuid == other.diskPartitionGuid &&
                       diskVolumeLabel == other.diskVolumeLabel &&
                       diskFileSystemPath == other.diskFileSystemPath;
            }
        };

        struct DecoderKey final
        {
            uint64 streamId = 0;
            String decoderId; // empty => auto

            bool operator==(DecoderKey const& other) const
            {
                return streamId == other.streamId && decoderId == other.decoderId;
            }
        };

        struct ResourceKey final
        {
            StreamKey streamKey;
            String decoderId; // "auto" or concrete decoder id

            bool operator==(ResourceKey const& other) const
            {
                return streamKey == other.streamKey && decoderId == other.decoderId;
            }
        };

        struct StreamKeyHash
        {
            size_t operator()(StreamKey const& k) const noexcept
            {
                auto h = std::hash<int32>{}(static_cast<int32>(k.kind));
                auto hc = [&](size_t v)
                {
                    h ^= v + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2);
                };
                hc(std::hash<String>{}(k.filePath));
                hc(std::hash<String>{}(k.url));
                hc(std::hash<uint64>{}(k.archiveBaseResourceId));
                hc(std::hash<String>{}(k.archiveEntryPath));
                hc(std::hash<int64>{}(k.diskPartitionIndex));
                hc(std::hash<String>{}(k.diskPartitionGuid));
                hc(std::hash<String>{}(k.diskVolumeLabel));
                hc(std::hash<String>{}(k.diskFileSystemPath));
                return h;
            }
        };

        struct DecoderKeyHash
        {
            size_t operator()(DecoderKey const& k) const noexcept
            {
                size_t h = std::hash<uint64>{}(k.streamId);
                h ^= std::hash<String>{}(k.decoderId) + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2);
                return h;
            }
        };

        struct ResourceKeyHash
        {
            size_t operator()(ResourceKey const& k) const noexcept
            {
                size_t h = StreamKeyHash{}(k.streamKey);
                h ^= std::hash<String>{}(k.decoderId) + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2);
                return h;
            }
        };

        struct StreamRecord final
        {
            SharedPtr<Stream> stream;
            ResourceLocation location;
            StreamKey key;
            FileExtension extension;
        };

        struct DecoderRecord final
        {
            SharedPtr<Decoder> decoder;
            uint64 streamId = 0;
            DecoderKey key;
        };

        struct ResourceRecord final
        {
            SharedPtr<Stream> stream;
            SharedPtr<Decoder> decoder;
            ResourceLocation location;
            ResourceKey key;
            StreamKey streamKey;
            ResourceId parentResourceId = 0;
            String decoderRegistryId;
        };

        HashMap<uint64, StreamRecord> streamTable;
        HashMap<StreamKey, uint64, StreamKeyHash> streamKeyToId;

        HashMap<uint64, DecoderRecord> decoderTable;
        HashMap<DecoderKey, uint64, DecoderKeyHash> decoderKeyToId; // key: (streamId, decoder registry id)

        HashMap<uint64, ResourceRecord> resourceTable;
        HashMap<ResourceKey, uint64, ResourceKeyHash> resourceKeyToId; // key: (stream key, decoder registry id)

        using ResourcesChangedCallback = std::function<void()>;
        ResourcesChangedCallback resourcesChangedCallback;

        using ResourceOpenedCallback = std::function<void(ResourceId, ResourceLocation const&, String const&)>;
        ResourceOpenedCallback resourceOpenedCallback;

    public:
        DataService();

        bool initialize() override;

        // Encoding option APIs
        void registerEncodingOption(EncodingOptionDefinition const& def);
        bool isEncodingOptionDefined(String const& key) const;
        Optional<Mosaic::AttributeValue> getEncodingOptionDefault(String const& key) const;
        Optional<int> getEncodingOptionType(String const& key) const;
        Result<HashMap<String, EncodingOptionValue>, String> parseEncodingOptionsJson(String const& jsonText) const;
        Result<bool, String> applyEncodingOption(String const& key, String const& value, HashMap<String, EncodingOptionValue>& options) const;
        void finalize() override;
        bool isInitialized() const override;

        void setResourcesChangedCallback(ResourcesChangedCallback cb)
        {
            resourcesChangedCallback = std::move(cb);
        }

        void setResourceOpenedCallback(ResourceOpenedCallback cb)
        {
            resourceOpenedCallback = std::move(cb);
        }

        void registerDecoder(DecoderInfo info);
        void registerEncoder(EncoderInfo info);

        void unregisterDecoder(String const& id);
        void unregisterEncoder(String const& id);

        DecoderInfo const* getDecoder(String const& decoderId) const;

        Vector<DecoderInfo const*> getDecodersForType(TypeId typeId) const;
        Vector<DecoderInfo const*> getDecodersForExtension(FileExtension const& extension) const;

        Vector<DecoderInfo const*> getAllDecoders() const;
        Vector<EncoderInfo const*> getAllEncoders() const;

        Optional<String> getPreferredDecoderForExtension(FileExtension const& extension) const;
        Optional<String> getPreferredEncoderForExtension(String const& extension) const;

        SharedPtr<Encoder> createEncoderById(String const& encoderId) const;
        SharedPtr<Encoder> createEncoderForTypeAndExtension(DataType const& type, String const& extension) const;

        SharedPtr<Decoder> createDecoder(
            DataSource& source,
            Optional<FileExtension> const& extension,
            TypeId typeId) const;

        SharedPtr<Decoder> createDecoderById(
            DataSource& source,
            String const& decoderId,
            TypeId typeId) const;

        DecoderInfo const* selectDecoderForSource(
            DataSource& source,
            FileExtension const& extension) const;

        // Data types registry
        void registerDataType(TypeId typeId);
        Vector<TypeId> getRegisteredDataTypes() const;

        // Handle store
        uint64 storeHandle(DataHandle handle);
        DataHandle* getHandle(uint64 id);
        bool releaseHandle(uint64 id);

        Vector<std::pair<uint64, DataHandle const*>> getAllHandles() const;

        // Encode APIs
        bool encodeHandleToFile(uint64 handleId, String const& outPath, String const& extension);

        // Locator registry APIs
        LocatorId registerLocator(LocatorSource src);
        Optional<LocatorSource> getLocator(LocatorId id) const;

        // Existing low-level stream/decoder APIs (kept internal)
        Optional<StreamId> openStream(ResourceLocation const& location);
        bool closeStream(StreamId id);
        SharedPtr<Stream> getStream(StreamId id) const;

        Optional<DecoderId> openDecoder(StreamId streamId, Optional<String> const& requestedDecoderId = nilOption);
        SharedPtr<Decoder> getDecoder(DecoderId id) const;
        bool closeDecoder(DecoderId id);

        // Unified resource APIs
        Result<ResourceId, DataServiceError> openResource(ResourceLocation const& location, Optional<String> const& decoderId = nilOption);
        std::future<Result<ResourceId, DataServiceError>> openResourceAsync(ResourceLocation const& location, Optional<String> const& decoderId = nilOption);
        bool closeResource(ResourceId id);
        Optional<ResourceLocation> getResourceLocation(ResourceId id) const;
        Optional<Decoder*> getResourceDecoder(ResourceId id);
        Optional<SharedPtr<Decoder>> getResourceDecoderShared(ResourceId id);
        Optional<String> getResourceDecoderId(ResourceId id) const;
        Vector<ResourceId> getAllResources() const;

        // Resource relationships
        Optional<ResourceId> getParentResource(ResourceId id) const;
        Vector<ResourceId> getChildResources(ResourceId id) const;

        // Introspection
        Vector<std::pair<StreamId, ResourceLocation>> getAllStreams() const;

    private:
        static StreamKey buildStreamKey(ResourceLocation const& loc);
    };
}
