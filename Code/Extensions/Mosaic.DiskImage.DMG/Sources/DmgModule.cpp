#include "DmgModule.hpp"
#include "DmgDecoder.hpp"
#include "HfsPlusArchiveDecoder.hpp"
#include "PartitionArchiveDecoder.hpp"

#include "Mosaic/Builtins/Data/Archive.hpp"
#include "Mosaic/Builtins/Data/DiskImage.hpp"
#include "Mosaic/Data/Decoder.hpp"
#include "Mosaic/Providers/DataProvider.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

namespace Mosaic
{
    bool DmgModule::initialize()
    {
        MOSAIC_REQUIRE_SERVICE(providerService, ProviderService);

        Data::DecoderInfo info{
            .id = "decoder.diskimage.dmg",
            .types = Data::DataType::make(
                MOSAIC_TYPE_ID(Mosaic::Data::DiskImage),
                {"dmg"}),
            .create = []()
            {
                return std::make_shared<DmgDecoder>();
            },
        };
        providerService.registerProvider<DataProvider>(this, info);

        Data::DecoderInfo info2{
            .id = "decoder.archive.partition",
            .types = Data::DataType::make(
                MOSAIC_TYPE_ID(Mosaic::Data::Archive),
                {"dmg", "img"}),
            .create = []()
            {
                return std::make_shared<PartitionArchiveDecoder>();
            },
        };
        providerService.registerProvider<DataProvider>(this, info2);

        Data::DecoderInfo info3{
            .id = "decoder.archive.hfsplus",
            .types = Data::DataType::make(
                MOSAIC_TYPE_ID(Mosaic::Data::Archive),
                {"hfs", "dmg", "img"}),
            .create = []()
            {
                return std::make_shared<HfsPlusArchiveDecoder>();
            },
        };
        providerService.registerProvider<DataProvider>(this, info3);

        return true;
    }

    void DmgModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::DmgModule, DMG)
