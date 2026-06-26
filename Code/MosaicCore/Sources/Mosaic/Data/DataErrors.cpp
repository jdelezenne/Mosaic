#include "Mosaic/Data/DataErrors.hpp"

namespace Mosaic::Data
{
    String dataServiceErrorToString(DataServiceError error)
    {
        switch (error)
        {
            case DataServiceError::Unknown:
                return "Unknown error";
            case DataServiceError::FileNotFound:
                return "File not found";
            case DataServiceError::FailedToOpenFile:
                return "Failed to open file";
            case DataServiceError::InvalidUrl:
                return "Invalid URL";
            case DataServiceError::HttpError:
                return "HTTP error";
            case DataServiceError::NetworkError:
                return "Network error";
            case DataServiceError::DecoderNotFound:
                return "Decoder not found";
            case DataServiceError::NoCompatibleDecoder:
                return "No compatible decoder found";
            case DataServiceError::DecoderInitializationFailed:
                return "Decoder initialization failed";
            case DataServiceError::DecodingFailed:
                return "Decoding failed";
            case DataServiceError::StreamNotFound:
                return "Stream not found";
            case DataServiceError::ResourceNotFound:
                return "Resource not found";
            case DataServiceError::InvalidResourceLocation:
                return "Invalid resource location";
            case DataServiceError::ArchiveEntryNotFound:
                return "Archive entry not found";
            case DataServiceError::DiskPartitionNotFound:
                return "Disk partition not found";
            case DataServiceError::UnsupportedResourceKind:
                return "Unsupported resource kind";
            default:
                return "Unknown error";
        }
    }
}

