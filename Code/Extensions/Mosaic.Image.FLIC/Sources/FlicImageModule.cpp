#include "FlicImageModule.hpp"
#include "FlicImageDecoder.hpp"
#include "FlicImageDetector.hpp"
#include "FlicImageEncoder.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Providers/DataProvider.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

namespace Mosaic::Flic
{
    bool FlicImageModule::initialize()
    {
        auto& providerService = getService<ProviderService>();

        Data::DecoderInfo decoder{
            .id = "decoder.image.flic",
            .types = Data::DataType::make(
                MOSAIC_TYPE_ID(Data::Image),
                {
                    "flc",
                    "fli",
                }),
            .create = []()
            {
                return std::make_shared<FlicImageDecoder>();
            },
            .detector = flicImageDetector,
        };

        Data::EncoderInfo encoder{
            .id = "encoder.image.flic",
            .types = Data::DataType::make(
                MOSAIC_TYPE_ID(Data::Image),
                {
                    "flc",
                    "fli",
                }),
            .create = []()
            {
                return std::make_unique<FlicImageEncoder>();
            },
        };

        providerService.registerProvider<DataProvider>(
            this,
            decoder,
            encoder);

        return true;
    }

    void FlicImageModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::Flic::FlicImageModule, FlicImageModule)
