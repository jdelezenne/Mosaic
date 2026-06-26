#include "BmpImageModule.hpp"
#include "BmpImageDecoder.hpp"
#include "BmpImageDetector.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Providers/DataProvider.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

namespace Mosaic::Bmp
{
    bool BmpImageModule::initialize()
    {
        auto& providerService = getService<ProviderService>();

        Data::DecoderInfo decoder{
            .id = "decoder.image.bmp",
            .types = Data::DataType::make(
                MOSAIC_TYPE_ID(Data::Image),
                {
                    "bmp",
                    "dib",
                }),
            .create = []()
            {
                return std::make_shared<BmpImageDecoder>();
            },
            .detector = bmpImageDetector,
        };

        providerService.registerProvider<DataProvider>(
            this,
            decoder);

        return true;
    }

    void BmpImageModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::Bmp::BmpImageModule, BmpImageModule)
