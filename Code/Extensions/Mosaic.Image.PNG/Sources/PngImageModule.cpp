#include "PngImageModule.hpp"
#include "PngImageDecoder.hpp"
#include "PngImageDetector.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Providers/DataProvider.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

namespace Mosaic::Png
{
    bool PngImageModule::initialize()
    {
        MOSAIC_REQUIRE_SERVICE(providerService, ProviderService);

        Data::DecoderInfo info{
            .id = "decoder.image.png",
            .types = Data::DataType::make(
                MOSAIC_TYPE_ID(Data::Image),
                {"png", "apng"}),
            .create = []()
            {
                return std::make_shared<PngImageDecoder>();
            },
            .detector = Png::pngImageDetector,
        };

        providerService.registerProvider<DataProvider>(this, info);
        return true;
    }

    void PngImageModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::Png::PngImageModule, PngImageModule)
