#include "GIFLIBImageModule.hpp"
#include "GIFLIBImageDecoder.hpp"
#include "GIFLIBImageEncoder.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Providers/DataProvider.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

namespace Mosaic::GIFLIB
{
    bool GIFLIBImageModule::initialize()
    {
        auto& providerService = getService<ProviderService>();

        Data::DecoderInfo decoder{
            .id = "decoder.image.giflib",
            .types = Data::DataType::make(
                MOSAIC_TYPE_ID(Data::Image),
                {
                    "gif",
                }),
            .create = []()
            {
                return std::make_shared<GIFLIBImageDecoder>();
            },
        };

        Data::EncoderInfo encoder{
            .id = "encoder.image.giflib",
            .types = Data::DataType::make(
                MOSAIC_TYPE_ID(Data::Image),
                {
                    "gif",
                }),
            .create = []()
            {
                return std::make_unique<GIFLIBImageEncoder>();
            },
        };

        providerService.registerProvider<DataProvider>(
            this,
            decoder,
            encoder);

        return true;
    }

    void GIFLIBImageModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::GIFLIB::GIFLIBImageModule, GIFLIBImageModule)
