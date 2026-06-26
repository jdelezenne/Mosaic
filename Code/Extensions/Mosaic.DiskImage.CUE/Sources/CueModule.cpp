#include "CueModule.hpp"
#include "CueArchiveDecoder.hpp"
#include "CueDecoder.hpp"

#include "Mosaic/Builtins/Data/Archive.hpp"
#include "Mosaic/Builtins/Data/DiskImage.hpp"
#include "Mosaic/Data/Decoder.hpp"
#include "Mosaic/Providers/DataProvider.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

namespace Mosaic
{
    bool CueModule::initialize()
    {
        MOSAIC_REQUIRE_SERVICE(providerService, ProviderService);

        Data::DecoderInfo diskInfo{
            .id = "decoder.diskimage.cue",
            .types = Data::DataType::make(
                MOSAIC_TYPE_ID(Mosaic::Data::DiskImage),
                {"cue", "bin", "img"}),
            .create = []()
            {
                return std::make_shared<CueDecoder>();
            },
        };
        providerService.registerProvider<DataProvider>(this, diskInfo);

        Data::DecoderInfo archiveInfo{
            .id = "decoder.archive.cue",
            .types = Data::DataType::make(
                MOSAIC_TYPE_ID(Mosaic::Data::Archive),
                {"cue", "bin", "img"}),
            .create = []()
            {
                return std::make_shared<CueArchiveDecoder>();
            },
        };
        providerService.registerProvider<DataProvider>(this, archiveInfo);

        return true;
    }

    void CueModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::CueModule, CUE)
