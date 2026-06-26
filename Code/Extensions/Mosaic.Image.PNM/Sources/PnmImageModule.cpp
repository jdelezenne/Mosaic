#include "PnmImageModule.hpp"
#include "PnmImageDecoder.hpp"
#include "PnmImageDetector.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Providers/DataProvider.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

namespace Mosaic::Pnm
{
    bool PnmImageModule::initialize()
    {
        auto& providerService = getService<ProviderService>();

        Data::DecoderInfo decoder{
            .id = "decoder.image.pnm",
            .types = Data::DataType::make(
                MOSAIC_TYPE_ID(Data::Image),
                {
                    "pbm",
                    "pgm",
                    "ppm",
                    "pnm",
                }),
            .create = []()
            {
                return std::make_shared<PnmImageDecoder>();
            },
            .detector = pnmImageDetector,
        };

        providerService.registerProvider<DataProvider>(
            this,
            decoder);

        return true;
    }

    void PnmImageModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::Pnm::PnmImageModule, PnmImageModule)
