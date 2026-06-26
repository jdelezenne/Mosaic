#include "SpngImageModule.hpp"
#include "SpngImageDecoder.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Providers/DataProvider.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

namespace Mosaic
{
    bool SpngImageModule::initialize()
    {
        MOSAIC_REQUIRE_SERVICE(providerService, ProviderService);

        Data::DecoderInfo info{
            .id = "decoder.image.spng",
            .types = Data::DataType::make(MOSAIC_TYPE_ID(Mosaic::Data::Image), {"png"}),
            .create = []()
            {
                return std::make_shared<SpngImageDecoder>();
            },
        };

        providerService.registerProvider<DataProvider>(this, info);
        return true;
    }

    void SpngImageModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::SpngImageModule, SpngImageModule)
