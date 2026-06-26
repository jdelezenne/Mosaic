#include "VocModule.hpp"
#include "VocDecoder.hpp"
#include "VocDetector.hpp"
#include "VocEncoder.hpp"

#include "Mosaic/Builtins/Data/Audio.hpp"
#include "Mosaic/Data/Decoder.hpp"
#include "Mosaic/Data/Encoder.hpp"
#include "Mosaic/Providers/DataProvider.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

namespace Mosaic::Voc
{
    bool VocModule::initialize()
    {
        auto& providerService = getService<ProviderService>();

        Data::DecoderInfo decoder{
            .id = "decoder.audio.voc",
            .types = Data::DataType::make(
                MOSAIC_TYPE_ID(Data::Audio),
                {
                    "voc",
                }),
            .create = []()
            {
                return std::make_shared<VocDecoder>();
            },
            .detector = vocDetector,
        };

        Data::EncoderInfo encoder{
            .id = "encoder.audio.voc",
            .types = Data::DataType::make(
                MOSAIC_TYPE_ID(Data::Audio),
                {
                    "voc",
                }),
            .create = []()
            {
                return std::make_unique<VocEncoder>();
            },
        };

        providerService.registerProvider<DataProvider>(
            this,
            decoder,
            encoder);

        return true;
    }

    void VocModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::Voc::VocModule, VocModule)

