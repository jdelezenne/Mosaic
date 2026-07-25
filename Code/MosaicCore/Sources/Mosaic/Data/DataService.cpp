#include "Mosaic/Data/DataService.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Data/ArchiveDecoder.hpp"
#include "Mosaic/Data/DataHandle.hpp"
#include "Mosaic/Data/Decoder.hpp"
#include "Mosaic/Data/Encoder.hpp"
#include "Mosaic/Network/HttpClient.hpp"
#include "Mosaic/Network/Url.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/Storage/FileStream.hpp"
#include "Mosaic/Storage/FileUtilities.hpp"
#include "Mosaic/Storage/MemoryStream.hpp"
#include "Mosaic/Storage/Path.hpp"
#include "Mosaic/Storage/Stream.hpp"

#include <nlohmann/json.hpp>
#include <future>

namespace Mosaic::Data
{
    DataService::DataService()
        : settingsService(getService<SettingsService>())
    {
    }

    bool DataService::initialize()
    {
        initialized = true;
        return true;
    }

    void DataService::registerEncodingOption(EncodingOptionDefinition const& def)
    {
        if (def.key.isEmpty())
        {
            return;
        }
        encodingOptions.registerOption(def);
    }

    bool DataService::isEncodingOptionDefined(String const& key) const
    {
        return encodingOptions.isDefined(key);
    }

    Optional<Mosaic::AttributeValue> DataService::getEncodingOptionDefault(String const& key) const
    {
        auto def = encodingOptions.getDefinition(key);
        if (def.hasValue())
        {
            AttributeValue out{};
            std::visit(
                [&](auto const& v)
                {
                    using VT = std::decay_t<decltype(v)>;

                    if constexpr (std::is_same_v<VT, bool>)
                    {
                        out = v;
                    }
                    else if constexpr (std::is_same_v<VT, int64>)
                    {
                        out = v;
                    }
                    else if constexpr (std::is_same_v<VT, double>)
                    {
                        out = v;
                    }
                    else if constexpr (std::is_same_v<VT, String>)
                    {
                        out = v;
                    }
                },
                def->defaultValue);
            return out;
        }
        return nilOption;
    }

    Optional<int> DataService::getEncodingOptionType(String const& key) const
    {
        auto def = encodingOptions.getDefinition(key);
        if (def.hasValue())
        {
            switch (def->type)
            {
                case EncodingOptionType::Bool:
                    return 0;
                case EncodingOptionType::Integer:
                    return 1;
                case EncodingOptionType::Float:
                    return 2;
                case EncodingOptionType::String:
                    return 3;
            }
        }
        return nilOption;
    }

    Result<HashMap<String, EncodingOptionValue>, String> DataService::parseEncodingOptionsJson(String const& jsonText) const
    {
        return encodingOptions.parseOptionsJson(jsonText);
    }

    Result<bool, String> DataService::applyEncodingOption(String const& key, String const& value, HashMap<String, EncodingOptionValue>& options) const
    {
        return encodingOptions.applyKeyValue(key, value, options);
    }

    void DataService::finalize()
    {
        decoderInfos.removeAll();
        encoderInfos.removeAll();
        dataTypes.removeAll();
        handleStore.removeAll();
        nextHandleId = 1;
        locatorTable.removeAll();
        nextLocatorId = 1;
        initialized = false;
    }

    bool DataService::isInitialized() const
    {
        return initialized;
    }

    void DataService::registerDecoder(DecoderInfo info)
    {
        decoderInfos.append(std::move(info));
    }

    void DataService::registerEncoder(EncoderInfo info)
    {
        encoderInfos.append(std::move(info));
    }

    void DataService::unregisterDecoder(String const& id)
    {
        auto iter = std::remove_if(
            decoderInfos.begin(), decoderInfos.end(), [&](DecoderInfo const& info)
            {
                return info.id == id;
            });
        decoderInfos.removeRange(iter, decoderInfos.end());
    }

    void DataService::unregisterEncoder(String const& id)
    {
        auto iter = std::remove_if(
            encoderInfos.begin(), encoderInfos.end(), [&](EncoderInfo const& info)
            {
                return info.id == id;
            });
        encoderInfos.removeRange(iter, encoderInfos.end());
    }

    DecoderInfo const* DataService::getDecoder(String const& decoderId) const
    {
        for (auto const& info : decoderInfos)
        {
            if (info.id == decoderId)
            {
                return &info;
            }
        }
        return nullptr;
    }

    Vector<DecoderInfo const*> DataService::getDecodersForType(TypeId typeId) const
    {
        Vector<DecoderInfo const*> matching;

        for (auto const& info : decoderInfos)
        {
            for (auto const& type : info.types)
            {
                if (type.typeId == typeId)
                {
                    matching.append(&info);
                    break;
                }
            }
        }

        return matching;
    }

    Vector<DecoderInfo const*> DataService::getDecodersForExtension(FileExtension const& extension) const
    {
        Vector<DecoderInfo const*> matching;

        for (auto const& info : decoderInfos)
        {
            for (auto const& type : info.types)
            {
                if (type.extension == extension)
                {
                    matching.append(&info);
                    break;
                }
            }
        }

        return matching;
    }

    Vector<DecoderInfo const*> DataService::getAllDecoders() const
    {
        Vector<DecoderInfo const*> result;
        result.reserve(decoderInfos.getCount());

        for (auto const& info : decoderInfos)
        {
            result.append(&info);
        }

        return result;
    }

    Vector<EncoderInfo const*> DataService::getAllEncoders() const
    {
        Vector<EncoderInfo const*> result;
        result.reserve(encoderInfos.getCount());

        for (auto const& info : encoderInfos)
        {
            result.append(&info);
        }

        return result;
    }

    Optional<String> DataService::getPreferredDecoderForExtension(FileExtension const& extension) const
    {
        String const& extNormalized = extension.getExtension();

        try
        {
            auto const json = settingsService.get<nlohmann::json>("data/associations/decoders");
            if (json.is_object() && json.contains(std::string(extNormalized)))
            {
                String const value = json[std::string(extNormalized)].get<std::string>();
                if (!value.isEmpty())
                {
                    return value;
                }
            }
        }
        catch (...)
        {
        }

        return nilOption;
    }

    Optional<String> DataService::getPreferredEncoderForExtension(String const& extension) const
    {
        String extLower = extension;
        if (extLower.startsWith('.'))
        {
            extLower = extLower.substring(1);
        }
        extLower = StringUtilities::toLower(extLower);

        try
        {
            auto const json = settingsService.get<nlohmann::json>("data/associations/encoders");
            if (json.is_object() && json.contains(std::string(extLower)))
            {
                String const value = json[std::string(extLower)].get<std::string>();
                if (!value.isEmpty())
                {
                    return value;
                }
            }
        }
        catch (...)
        {
        }

        return nilOption;
    }

    SharedPtr<Encoder> DataService::createEncoderById(String const& encoderId) const
    {
        for (auto const& info : encoderInfos)
        {
            if (info.id == encoderId)
            {
                auto encoder = info.create();
                return encoder;
            }
        }

        return {};
    }

    SharedPtr<Encoder> DataService::createEncoderForTypeAndExtension(DataType const& type, String const& extension) const
    {
        for (auto const& info : encoderInfos)
        {
            bool typeMatch = false;
            bool extensionMatch = false;
            for (auto const& encoderType : info.types)
            {
                if (encoderType.typeId == type.typeId)
                {
                    typeMatch = true;
                }
                if (StringUtilities::compareIgnoreCase(encoderType.extension.getExtension(), extension) == 0)
                {
                    extensionMatch = true;
                }
            }

            if (typeMatch && extensionMatch)
            {
                auto encoder = info.create();
                return encoder;
            }
        }

        return {};
    }

    SharedPtr<Decoder> DataService::createDecoderById(
        DataSource& source,
        String const& decoderId,
        TypeId typeId) const
    {
        auto info = getDecoder(decoderId);

        if (info == nullptr)
        {
            return nullptr;
        }

        bool typeMatch = false;
        for (auto const& type : info->types)
        {
            if (type.typeId == typeId)
            {
                typeMatch = true;
                break;
            }
        }

        if (!typeMatch)
        {
            return nullptr;
        }

        auto decoder = info->create();
        if (decoder == nullptr)
        {
            return nullptr;
        }

        // Prefer registry-level detector (required)
        if (info->detector != nullptr)
        {
            auto detectorResult = info->detector(source);
            if (!detectorResult.hasValue() || detectorResult.getValue().typeId != typeId)
            {
                return nullptr;
            }
        }
        else
        {
            return nullptr;
        }

        return decoder;
    }

    SharedPtr<Decoder> DataService::createDecoder(
        DataSource& source,
        Optional<FileExtension> const& extension,
        TypeId typeId) const
    {
        auto decoders = getDecodersForType(typeId);

        for (auto const* info : decoders)
        {
            bool extensionAllowed = !extension.hasValue() || extension->isEmpty();

            if (!extensionAllowed)
            {
                for (auto const& type : info->types)
                {
                    if (type.extension == extension.getValue())
                    {
                        extensionAllowed = true;
                        break;
                    }
                }
            }

            if (!extensionAllowed)
            {
                continue;
            }

            auto decoder = info->create();
            if (decoder == nullptr)
            {
                continue;
            }

            if (info->detector != nullptr)
            {
                auto detectorResult = info->detector(source);
                if (!detectorResult.hasValue() || detectorResult.getValue().typeId != typeId)
                {
                    continue;
                }
            }
            else
            {
                continue;
            }

            return decoder;
        }

        return nullptr;
    }

    DecoderInfo const* DataService::selectDecoderForSource(
        DataSource& source,
        FileExtension const& extension) const
    {
        auto candidates = getDecodersForExtension(extension);

        auto preferredDecoderId = getPreferredDecoderForExtension(extension);
        if (preferredDecoderId.hasValue())
        {
            String const& prefId = preferredDecoderId.getValue();
            for (auto const* info : candidates)
            {
                if (info->id == prefId)
                {
                    if (info->detector != nullptr)
                    {
                        source.stream->seek(0, StreamSeekOrigin::Begin);
                        auto detectorResult = info->detector(source);
                        if (detectorResult.hasValue())
                        {
                            return info;
                        }
                    }
                    else
                    {
                        return info;
                    }
                }
            }
        }

        for (auto const* info : candidates)
        {
            if (info->detector != nullptr)
            {
                source.stream->seek(0, StreamSeekOrigin::Begin);

                auto detectorResult = info->detector(source);

                if (!detectorResult.hasValue())
                {
                    continue;
                }
            }

            return info;
        }

        return nullptr;
    }

    void DataService::registerDataType(TypeId typeId)
    {
        if (dataTypes.contains(typeId))
        {
            return;
        }

        dataTypes.append(typeId);
    }

    Vector<TypeId> DataService::getRegisteredDataTypes() const
    {
        return dataTypes;
    }

    uint64 DataService::storeHandle(DataHandle handle)
    {
        uint64 id = nextHandleId++;
        handleStore[id] = std::move(handle);
        return id;
    }

    DataHandle* DataService::getHandle(uint64 id)
    {
        auto iter = handleStore.find(id);
        if (iter == handleStore.end())
        {
            return nullptr;
        }

        return &iter->second;
    }

    bool DataService::releaseHandle(uint64 id)
    {
        return handleStore.remove(id) > 0;
    }

    Vector<std::pair<uint64, DataHandle const*>> DataService::getAllHandles() const
    {
        Vector<std::pair<uint64, DataHandle const*>> result;
        result.reserve(handleStore.getCount());

        for (auto const& kv : handleStore)
        {
            result.append({kv.first, &kv.second});
        }

        return result;
    }

    LocatorId DataService::registerLocator(LocatorSource source)
    {
        if (source.id == 0)
        {
            source.id = nextLocatorId++;
        }

        locatorTable.append(source);
        return source.id;
    }

    Optional<LocatorSource> DataService::getLocator(LocatorId id) const
    {
        for (auto const& s : locatorTable)
        {
            if (s.id == id)
            {
                return s;
            }
        }

        return nilOption;
    }

    bool DataService::encodeHandleToFile(uint64 handleId, String const& outPath, String const& extension)
    {
        auto* handlePtr = getHandle(handleId);
        if (handlePtr == nullptr)
        {
            return false;
        }

        String ext = extension;
        if (ext.isEmpty())
        {
            ext = Path(outPath).extension();
        }

        auto encoder = createEncoderForTypeAndExtension(handlePtr->getType(), ext);
        if (encoder == nullptr)
        {
            return false;
        }

        FileUtilities::createDirectories(Path(outPath).parentPath());
        auto outStream = Mosaic::makeShared<FileStream>();
        if (!outStream->open(Path(outPath), FileMode::Truncate))
        {
            return false;
        }

        Data::EncodingContext context{
            .type = handlePtr->getType(),
            .decoder = nullptr,
            .stream = outStream.get(),
            .extension = ext,
        };

        auto initResult = encoder->initialize(context);
        if (initResult.isError())
        {
            return false;
        }

        auto encodingResult = encoder->encode();
        encoder->finalize();
        return !encodingResult.isError();
    }

    DataService::StreamKey DataService::buildStreamKey(ResourceLocation const& location)
    {
        DataService::StreamKey key;
        key.kind = location.kind;
        switch (location.kind)
        {
            case ResourceKind::File:
            {
                auto const& file = std::get<FileLocation>(location.value);
                key.filePath = file.absolutePath;
                break;
            }

            case ResourceKind::Url:
            {
                auto const& url = std::get<UrlLocation>(location.value);
                key.url = url.url;
                break;
            }

            case ResourceKind::Archive:
            {
                auto const& archive = std::get<ArchiveLocation>(location.value);
                key.archiveBaseResourceId = archive.baseResourceId;
                key.archiveEntryPath = archive.entryPath;
                break;
            }

            case ResourceKind::Disk:
            {
                auto const& d = std::get<DiskLocation>(location.value);
                key.diskPartitionIndex = d.partitionIndex;
                key.diskPartitionGuid = d.partitionGuid;
                key.diskVolumeLabel = d.volumeLabel;
                key.diskFileSystemPath = d.fileSystemPath;
                break;
            }
        }

        return key;
    }

    Optional<DataService::StreamId> DataService::openStream(ResourceLocation const& location)
    {
        StreamKey key = buildStreamKey(location);
        if (auto iter = streamKeyToId.find(key); iter != streamKeyToId.end())
        {
            return iter->second;
        }

        SharedPtr<Stream> stream;
        String extension;

        switch (location.kind)
        {
            case ResourceKind::File:
            {
                auto const& file = std::get<FileLocation>(location.value);
                auto fileStream = Mosaic::makeShared<FileStream>();
                if (!fileStream->open(Path(file.absolutePath), FileMode::Read))
                {
                    return nilOption;
                }

                extension = Path(file.absolutePath).extension();
                if (extension.startsWith('.'))
                {
                    extension = extension.substring(1);
                }

                stream = fileStream;
                break;
            }

            case ResourceKind::Url:
            {
                auto const& url = std::get<UrlLocation>(location.value);
                if (!Network::UrlUtilities::isValid(url.url))
                {
                    return nilOption;
                }

                Network::HttpClient httpClient;
                auto response = httpClient.getRequest(url.url);
                if (!response.isSuccess())
                {
                    return nilOption;
                }

                Vector<uint8> bytes;
                bytes.resize(response.body.getCount());
                std::memcpy(bytes.asMutablePointer(), response.body.asPointer(), response.body.getCount());
                auto memoryStream = Mosaic::makeShared<MemoryStream>(std::move(bytes));
                if (auto parsed = Network::UrlUtilities::parse(url.url))
                {
                    extension = Path(parsed->path).extension();

                    if (extension.startsWith('.'))
                    {
                        extension = extension.substring(1);
                    }
                }

                stream = memoryStream;
                break;
            }

            case ResourceKind::Archive:
            {
                auto const& archive = std::get<ArchiveLocation>(location.value);
                auto resourceIter = resourceTable.find(archive.baseResourceId);
                if (resourceIter == resourceTable.end())
                {
                    return nilOption;
                }

                auto archiveDecoder = std::static_pointer_cast<ArchiveDecoder>(resourceIter->second.decoder);
                if (!archiveDecoder)
                {
                    return nilOption;
                }

                DataSource entry = archiveDecoder->getEntry(archive.entryPath);
                if (entry.stream == nullptr)
                {
                    return nilOption;
                }

                extension = Path(archive.entryPath).extension();
                if (extension.startsWith('.'))
                {
                    extension = extension.substring(1);
                }
                stream = entry.stream;
                break;
            }

            case ResourceKind::Disk:
            {
                return nilOption; // Not implemented
            }
        }

        if (stream == nullptr)
        {
            return nilOption;
        }

        uint64 id = nextStreamId++;
        StreamRecord record{
            .stream = stream,
            .location = location,
            .key = key,
            .extension = extension,
        };
        streamTable[id] = std::move(record);
        streamKeyToId[key] = id;
        return id;
    }

    bool DataService::closeStream(StreamId id)
    {
        auto iter = streamTable.find(id);
        if (iter == streamTable.end())
        {
            return false;
        }
        auto& record = iter->second;

        Vector<uint64> decodersToClose;
        for (auto const& kv : decoderTable)
        {
            if (kv.second.streamId == id)
            {
                decodersToClose.append(kv.first);
            }
        }
        for (auto did : decodersToClose)
        {
            closeDecoder(did);
        }
        streamKeyToId.remove(record.key);
        streamTable.remove(id);
        return true;
    }

    SharedPtr<Stream> DataService::getStream(StreamId id) const
    {
        auto iter = streamTable.find(id);
        if (iter == streamTable.end())
        {
            return nullptr;
        }
        return iter->second.stream;
    }

    Optional<DataService::DecoderId> DataService::openDecoder(StreamId streamId, Optional<String> const& requestedDecoderId)
    {
        auto streamIter = streamTable.find(streamId);
        if (streamIter == streamTable.end())
        {
            return nilOption;
        }

        String decoderId = requestedDecoderId.hasValue() ? requestedDecoderId.getValue() : String();
        DecoderKey key;
        key.streamId = streamId;
        key.decoderId = decoderId;

        if (auto iter = decoderKeyToId.find(key); iter != decoderKeyToId.end())
        {
            return iter->second;
        }

        DataSource dataSource;
        dataSource.stream = streamIter->second.stream;
        dataSource.location = streamIter->second.location;
        SharedPtr<Decoder> decoder;

        if (!decoderId.isEmpty())
        {
            auto info = getDecoder(decoderId);
            if (info == nullptr)
            {
                return nilOption;
            }

            // Find archive matching typeId for this decoder entry
            TypeId typeId = info->types.isEmpty() ? Mosaic::TypeId::Invalid : info->types.front().typeId;
            decoder = createDecoderById(dataSource, decoderId, typeId);
            if (decoder != nullptr)
            {
                decoder->setDecoderId(decoderId);
            }
        }
        else
        {
            auto const* decoderInfo = selectDecoderForSource(dataSource, streamIter->second.extension);
            if (decoderInfo != nullptr)
            {
                dataSource.stream->seek(0, StreamSeekOrigin::Begin);
                decoder = decoderInfo->create();
                if (decoder != nullptr)
                {
                    decoderId = decoderInfo->id;
                    decoder->setDecoderId(decoderId);
                }
            }
        }

        if (decoder == nullptr)
        {
            return nilOption;
        }

        uint64 id = nextDecoderInstanceId++;

        DecoderRecord record;
        record.decoder = decoder;
        record.streamId = streamId;
        record.key = key;

        decoderTable[id] = std::move(record);
        decoderKeyToId[key] = id;

        return id;
    }

    SharedPtr<Decoder> DataService::getDecoder(DecoderId id) const
    {
        auto iter = decoderTable.find(id);

        if (iter == decoderTable.end())
        {
            return nullptr;
        }

        return iter->second.decoder;
    }

    bool DataService::closeDecoder(DecoderId id)
    {
        auto iter = decoderTable.find(id);
        if (iter == decoderTable.end())
        {
            return false;
        }

        auto& record = iter->second;

        decoderKeyToId.remove(record.key);
        uint64 streamId = record.streamId;
        decoderTable.remove(id);

        bool anyDecoderLeft = false;
        for (auto const& kv : decoderTable)
        {
            if (kv.second.streamId == streamId)
            {
                anyDecoderLeft = true;
                break;
            }
        }

        if (!anyDecoderLeft)
        {
            closeStream(streamId);
        }

        return true;
    }

    Vector<std::pair<DataService::StreamId, ResourceLocation>> DataService::getAllStreams() const
    {
        Vector<std::pair<StreamId, ResourceLocation>> results;
        results.reserve(streamTable.getCount());

        for (auto const& kv : streamTable)
        {
            results.append({kv.first, kv.second.location});
        }

        return results;
    }

    Result<DataService::ResourceId, DataServiceError> DataService::openResource(ResourceLocation const& location, Optional<String> const& requestedDecoderId)
    {
        StreamKey streamKey = buildStreamKey(location);

        if (requestedDecoderId.hasValue())
        {
            String decoderId = requestedDecoderId.getValue();
            ResourceKey resourceKey{streamKey, decoderId};

            if (auto iter = resourceKeyToId.find(resourceKey); iter != resourceKeyToId.end())
            {
                ResourceId existingId = iter->second;

                if (resourceOpenedCallback)
                {
                    resourceOpenedCallback(existingId, location, decoderId);
                }

                return existingId;
            }
        }
        else
        {
            for (auto const& [resourceId, record] : resourceTable)
            {
                if (record.streamKey == streamKey)
                {
                    if (resourceOpenedCallback)
                    {
                        resourceOpenedCallback(resourceId, location, record.decoderRegistryId);
                    }

                    return resourceId;
                }
            }
        }

        SharedPtr<Stream> stream;
        String extension;

        switch (location.kind)
        {
            case ResourceKind::File:
            {
                auto const& file = std::get<FileLocation>(location.value);
                auto fileStream = Mosaic::makeShared<FileStream>();
                if (!fileStream->open(Path(file.absolutePath), FileMode::Read))
                {
                    return DataServiceError::FailedToOpenFile;
                }

                extension = Path(file.absolutePath).extension();
                stream = fileStream;
                break;
            }

            case ResourceKind::Url:
            {
                auto const& url = std::get<UrlLocation>(location.value);
                if (!Network::UrlUtilities::isValid(url.url))
                {
                    return DataServiceError::InvalidUrl;
                }

                Network::HttpClient httpClient;
                auto response = httpClient.getRequest(url.url);
                if (!response.isSuccess())
                {
                    return DataServiceError::HttpError;
                }

                Vector<uint8> bytes;
                bytes.resize(response.body.getCount());
                std::memcpy(bytes.asMutablePointer(), response.body.asPointer(), response.body.getCount());
                auto memoryStream = Mosaic::makeShared<MemoryStream>(std::move(bytes));

                if (auto parsed = Network::UrlUtilities::parse(url.url))
                {
                    extension = Path(parsed->path).extension();
                }

                stream = memoryStream;
                break;
            }

            case ResourceKind::Archive:
            {
                auto const& archive = std::get<ArchiveLocation>(location.value);
                auto resourceIter = resourceTable.find(archive.baseResourceId);
                if (resourceIter == resourceTable.end())
                {
                    return DataServiceError::ResourceNotFound;
                }

                auto archiveDecoder = std::static_pointer_cast<ArchiveDecoder>(resourceIter->second.decoder);
                if (!archiveDecoder)
                {
                    return DataServiceError::InvalidResourceLocation;
                }

                DataSource entry = archiveDecoder->getEntry(archive.entryPath);
                if (entry.stream == nullptr)
                {
                    return DataServiceError::ArchiveEntryNotFound;
                }

                extension = Path(archive.entryPath).extension();
                streamKey = buildStreamKey(location);
                stream = entry.stream;
                break;
            }

            case ResourceKind::Disk:
            {
                return DataServiceError::UnsupportedResourceKind;
            }
        }

        if (stream == nullptr)
        {
            return DataServiceError::StreamNotFound;
        }

        DataSource dataSource;
        dataSource.stream = stream;
        dataSource.location = location;

        SharedPtr<Decoder> decoder;
        String usedDecoderId;

        DecoderInfo const* decoderInfo = nullptr;

        if (requestedDecoderId.hasValue())
        {
            String decoderId = requestedDecoderId.getValue();
            auto info = getDecoder(decoderId);
            if (info == nullptr)
            {
                return DataServiceError::DecoderNotFound;
            }

            decoderInfo = info;
        }
        else
        {
            decoderInfo = selectDecoderForSource(dataSource, extension);

            if (decoderInfo == nullptr)
            {
                return DataServiceError::NoCompatibleDecoder;
            }
        }

        usedDecoderId = decoderInfo->id;

        ResourceKey finalKey{streamKey, usedDecoderId};
        if (auto resourceKeyToIdIter = resourceKeyToId.find(finalKey); resourceKeyToIdIter != resourceKeyToId.end())
        {
            ResourceId existingId = resourceKeyToIdIter->second;

            if (resourceOpenedCallback)
            {
                resourceOpenedCallback(existingId, location, usedDecoderId);
            }

            return existingId;
        }

        dataSource.stream->seek(0, StreamSeekOrigin::Begin);

        decoder = decoderInfo->create();

        if (decoder == nullptr)
        {
            return DataServiceError::DecoderInitializationFailed;
        }

        decoder->setDecoderId(decoderInfo->id);

        auto initResult = decoder->initialize(dataSource);
        if (initResult.isError())
        {
            return DataServiceError::DecoderInitializationFailed;
        }

        auto decodeResult = decoder->decode();
        if (decodeResult.isError())
        {
            return DataServiceError::DecodingFailed;
        }

        ResourceId id = nextResourceId++;
        ResourceRecord record{
            .stream = stream,
            .decoder = decoder,
            .location = location,
            .key = finalKey,
            .streamKey = streamKey,
            .decoderRegistryId = usedDecoderId,
        };

        if (location.kind == ResourceKind::Archive)
        {
            auto const& archive = std::get<ArchiveLocation>(location.value);
            record.parentResourceId = archive.baseResourceId;
        }

        resourceTable[id] = std::move(record);
        resourceKeyToId[finalKey] = id;

        if (resourcesChangedCallback)
        {
            resourcesChangedCallback();
        }

        if (resourceOpenedCallback)
        {
            resourceOpenedCallback(id, location, usedDecoderId);
        }

        return id;
    }

    std::future<Result<DataService::ResourceId, DataServiceError>> DataService::openResourceAsync(ResourceLocation const& location, Optional<String> const& decoderId)
    {
        return std::async(
            std::launch::async,
            [this, location, decoderId]()
            {
                return openResource(location, decoderId);
            });
    }

    bool DataService::closeResource(ResourceId id)
    {
        auto iter = resourceTable.find(id);
        if (iter == resourceTable.end())
        {
            return false;
        }

        auto& record = iter->second;

        Vector<ResourceId> children;
        for (auto const& kv : resourceTable)
        {
            if (kv.second.parentResourceId == id)
            {
                children.append(kv.first);
            }
        }

        for (auto childId : children)
        {
            closeResource(childId);
        }

        resourceKeyToId.remove(record.key);
        resourceTable.remove(id);

        if (resourcesChangedCallback)
        {
            resourcesChangedCallback();
        }

        return true;
    }

    Optional<ResourceLocation> DataService::getResourceLocation(ResourceId id) const
    {
        auto iter = resourceTable.find(id);

        if (iter == resourceTable.end())
        {
            return nilOption;
        }

        return iter->second.location;
    }

    Optional<Decoder*> DataService::getResourceDecoder(ResourceId id)
    {
        auto iter = resourceTable.find(id);

        if (iter == resourceTable.end())
        {
            return nilOption;
        }

        return iter->second.decoder.get();
    }

    Optional<SharedPtr<Decoder>> DataService::getResourceDecoderShared(ResourceId id)
    {
        auto iter = resourceTable.find(id);

        if (iter == resourceTable.end())
        {
            return nilOption;
        }

        return iter->second.decoder;
    }

    Optional<String> DataService::getResourceDecoderId(ResourceId id) const
    {
        auto iter = resourceTable.find(id);

        if (iter == resourceTable.end())
        {
            return nilOption;
        }

        return iter->second.decoderRegistryId;
    }

    Vector<DataService::ResourceId> DataService::getAllResources() const
    {
        Vector<ResourceId> ids;
        ids.reserve(resourceTable.getCount());

        for (auto const& kv : resourceTable)
        {
            ids.append(kv.first);
        }

        return ids;
    }

    Optional<DataService::ResourceId> DataService::getParentResource(ResourceId id) const
    {
        auto iter = resourceTable.find(id);
        if (iter == resourceTable.end())
        {
            return nilOption;
        }

        ResourceId parentId = iter->second.parentResourceId;
        if (parentId == 0)
        {
            return nilOption;
        }

        return parentId;
    }

    Vector<DataService::ResourceId> DataService::getChildResources(ResourceId id) const
    {
        Vector<ResourceId> out;

        for (auto const& kv : resourceTable)
        {
            if (kv.second.parentResourceId == id)
            {
                out.append(kv.first);
            }
        }

        return out;
    }
}
