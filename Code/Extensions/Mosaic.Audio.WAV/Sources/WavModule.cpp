#include "WavModule.hpp"
#include "WavDecoder.hpp"
#include "WavDetector.hpp"
#include "WavEncoder.hpp"

#include "Mosaic/Builtins/Data/Audio.hpp"
#include "Mosaic/Data/Decoder.hpp"
#include "Mosaic/Data/Encoder.hpp"
#include "Mosaic/Providers/DataProvider.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

namespace Mosaic::Wav
{
    bool WavModule::initialize()
    {
        auto& providerService = getService<ProviderService>();

        Data::DecoderInfo decoder{
            .id = "decoder.audio.wav",
            .types = Data::DataType::make(
                MOSAIC_TYPE_ID(Data::Audio),
                {
                    "wav",
                }),
            .create = []()
            {
                return std::make_shared<WavDecoder>();
            },
            .detector = wavDetector,
        };

        Data::EncoderInfo encoder{
            .id = "encoder.audio.wav",
            .types = Data::DataType::make(
                MOSAIC_TYPE_ID(Data::Audio),
                {
                    "wav",
                }),
            .create = []()
            {
                return std::make_unique<WavEncoder>();
            },
        };

        providerService.registerProvider<DataProvider>(
            this,
            decoder,
            encoder);

        return true;
    }

    void WavModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::Wav::WavModule, WavModule)
