#pragma once

#include "Mosaic/Core/Result.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Data/DataHandle.hpp"
#include "Mosaic/Storage/Stream.hpp"

namespace Mosaic::Data
{
    struct JsonWriteOptions final
    {
        bool useBase64 = true;
    };

    struct ConsoleWriteOptions final
    {
        bool showTypes = false;
        bool showSections = true;
    };

    Result<usize, String> serializeDataToBinary(DataHandle handle, Stream& stream);

    Result<usize, String> serializeDataToJson(
        DataHandle handle,
        Stream& stream,
        JsonWriteOptions const& options = {});

    Result<String, String> serializeDataToJsonString(
        DataHandle handle,
        JsonWriteOptions const& options = {});

    Result<String, String> serializeValueToJsonString(
        TypeDescriptor const* typeDescriptor,
        void const* ptr,
        JsonWriteOptions const& options = {});

    void renderObjectToConsole(
        TypeDescriptor const* typeDescriptor, 
        void const* instance, 
        ConsoleWriteOptions const& options = {});
    
    void renderValueToConsole(TypeDescriptor const* typeDescriptor, void const* ptr);
    void renderTypeToConsole(TypeDescriptor const* typeDescriptor, bool showQualified = false);

    String encodeVectorUint8ToBase64(TypeDescriptor const* vectorType, void const* vecPtr);

    Result<usize, String> deserializeDataFromBinary(uint64 id, Stream& stream);

    Result<usize, String> deserializeDataFromJson(uint64 id, Stream& stream);
}
