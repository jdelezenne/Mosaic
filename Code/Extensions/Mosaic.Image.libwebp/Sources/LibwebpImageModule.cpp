#include "LibwebpImageModule.hpp"
#include "LibwebpImageDecoder.hpp"
#include "LibwebpImageEncoder.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Providers/DataProvider.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

namespace Mosaic::libwebp
{
    bool libwebpImageModule::initialize()
    {
        auto& providerService = getService<ProviderService>();

        Data::DecoderInfo decoder{
            .id = "decoder.image.libwebp",
            .types = Data::DataType::make(
                MOSAIC_TYPE_ID(Data::Image),
                {
                    "webp",
                }),
            .create = []()
            {
                return std::make_shared<libwebpImageDecoder>();
            },
        };

        Data::EncoderInfo encoder{
            .id = "encoder.image.libwebp",
            .types = Data::DataType::make(
                MOSAIC_TYPE_ID(Data::Image),
                {
                    "webp",
                }),
            .create = []()
            {
                return std::make_unique<libwebpImageEncoder>();
            },
        };

        providerService.registerProvider<DataProvider>(
            this,
            decoder,
            encoder);

        return true;
    }

    void libwebpImageModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::libwebp::libwebpImageModule, libwebpImageModule)
