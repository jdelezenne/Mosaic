#include "StbImageModule.hpp"
#include "StbAnimatedImageDecoder.hpp"
#include "StbImageDecoder.hpp"
#include "StbImageEncoder.hpp"

#include "Mosaic/Providers/DataProvider.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

namespace Mosaic
{
    bool StbImageModule::initialize()
    {
        auto& providerService = getService<ProviderService>();

        Data::DecoderInfo decoder{
            .id = "decoder.image.stb",
            .types = Data::DataType::make(
                getTypeId<Data::Image>(),
                {
                    "bmp",
                    "hdr",
                    "jpeg",
                    "jpg",
                    "pic",
                    "png",
                    "pnm",
                    "psd",
                    "tga",
                    "webp",
                }),
            .create = []()
            {
                return std::make_shared<StbImageDecoder>();
            },
        };

        Data::DecoderInfo gifDecoder{
            .id = "decoder.image.stb.gif",
            .types = Data::DataType::make(
                getTypeId<Data::Image>(),
                {
                    "gif",
                }),
            .create = []()
            {
                return std::make_shared<StbAnimatedImageDecoder>();
            },
        };

        Data::EncoderInfo encoder{
            .id = "encoder.image.stb",
            .types = Data::DataType::make(
                getTypeId<Data::Image>(),
                {
                    "png",
                    "jpg",
                    "jpeg",
                    "bmp",
                    "tga",
                }),
            .create = []()
            {
                return std::make_unique<StbImageEncoder>();
            },
        };

        providerService.registerProvider<DataProvider>(
            this,
            Vector<Data::DecoderInfo>{decoder, gifDecoder},
            Vector<Data::EncoderInfo>{encoder});

        return true;
    }

    void StbImageModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::StbImageModule, StbImageModule)
