#include "IsoModule.hpp"
#include "IsoArchiveDecoder.hpp"
#include "IsoDecoder.hpp"

#include "Mosaic/Builtins/Data/DiskImage.hpp"
#include "Mosaic/Data/Decoder.hpp"
#include "Mosaic/Providers/DataProvider.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

namespace Mosaic
{
    bool IsoModule::initialize()
    {
        MOSAIC_REQUIRE_SERVICE(providerService, ProviderService);

        Data::DecoderInfo info{
            .id = "decoder.diskimage.iso",
            .types = Data::DataType::make(
                MOSAIC_TYPE_ID(Mosaic::Data::DiskImage),
                {"iso"}),
            .create = []()
            {
                return std::make_shared<IsoDecoder>();
            },
        };

        providerService.registerProvider<DataProvider>(this, info);

        Data::DecoderInfo info2{
            .id = "decoder.archive.iso",
            .types = Data::DataType::make(
                MOSAIC_TYPE_ID(Mosaic::Data::Archive),
                {"iso"}),
            .create = []()
            {
                return std::make_shared<IsoArchiveDecoder>();
            },
        };

        providerService.registerProvider<DataProvider>(this, info2);

        return true;
    }

    void IsoModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::IsoModule, ISO)
