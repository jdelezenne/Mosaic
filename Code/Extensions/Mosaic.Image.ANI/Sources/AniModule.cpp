#include "AniModule.hpp"
#include "AniDecoder.hpp"
#include "AniImageDetector.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Data/Decoder.hpp"
#include "Mosaic/Providers/DataProvider.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

namespace Mosaic
{
    bool AniModule::initialize()
    {
        MOSAIC_REQUIRE_SERVICE(providerService, ProviderService);

        Data::DecoderInfo info{
            .id = "decoder.image.ani",
            .types = Data::DataType::make(MOSAIC_TYPE_ID(Data::Image), {"ani"}),
            .create = []()
            {
                return std::make_shared<AniDecoder>();
            },
            .detector = aniImageDetector,
        };

        providerService.registerProvider<DataProvider>(this, info);
        return true;
    }

    void AniModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::AniModule, Ani)
