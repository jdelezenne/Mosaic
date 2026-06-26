#include "AviModule.hpp"
#include "AviDecoder.hpp"

#include "Mosaic/Builtins/Data/Video.hpp"
#include "Mosaic/Data/Decoder.hpp"
#include "Mosaic/Providers/DataProvider.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

namespace Mosaic::Avi
{
    bool AviModule::initialize()
    {
        MOSAIC_REQUIRE_SERVICE(providerService, ProviderService);

        Data::DecoderInfo info{
            .id = "decoder.video.avi",
            .types = Data::DataType::make(
                MOSAIC_TYPE_ID(Data::Video),
                {"avi"}),
            .create = []()
            {
                return std::make_shared<AviDecoder>();
            },
        };
        providerService.registerProvider<DataProvider>(this, info);
        return true;
    }

    void AviModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::Avi::AviModule, AviModule)
