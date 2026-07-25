#include "ZipModule.hpp"
#include "ZipDecoder.hpp"

#include "Mosaic/Builtins/Data/Archive.hpp"
#include "Mosaic/Data/Decoder.hpp"
#include "Mosaic/Providers/DataProvider.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

namespace Mosaic::Archive::Zip
{
    bool ZipModule::initialize()
    {
        MOSAIC_REQUIRE_SERVICE(providerService, ProviderService);

        Data::DecoderInfo info{
            .id = "decoder.archive.zip",
            .types = Data::DataType::make(
                Mosaic::getTypeId<Mosaic::Data::Archive>(),
                {"zip"}),
            .create = []()
            {
                return Mosaic::makeShared<ZipDecoder>();
            },
        };

        providerService.registerProvider<DataProvider>(this, info);
        return true;
    }

    void ZipModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::Archive::Zip::ZipModule, ZipModule)
