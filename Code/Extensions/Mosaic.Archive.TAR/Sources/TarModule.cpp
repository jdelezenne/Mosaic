#include "TarModule.hpp"
#include "TarDecoder.hpp"

#include "Mosaic/Builtins/Data/Archive.hpp"
#include "Mosaic/Data/Decoder.hpp"
#include "Mosaic/Providers/DataProvider.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

namespace Mosaic
{
    bool TarModule::initialize()
    {
        MOSAIC_REQUIRE_SERVICE(providerService, ProviderService);

        Data::DecoderInfo info{
            .id = "decoder.archive.tar",
            .types = Data::DataType::make(
                Mosaic::getTypeId<Mosaic::Data::Archive>(),
                {"tar", "tgz", "gz", "txz", "xz"}),
            .create = []()
            {
                return Mosaic::makeShared<TarDecoder>();
            },
        };

        providerService.registerProvider<DataProvider>(this, info);
        return true;
    }

    void TarModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::TarModule, TarModule)
