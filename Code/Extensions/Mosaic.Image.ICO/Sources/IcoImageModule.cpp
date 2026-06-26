#include "IcoImageModule.hpp"
#include "IcoImageDetector.hpp"
#include "IcoImageDecoder.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Providers/DataProvider.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

namespace Mosaic::Ico
{
    bool IcoImageModule::initialize()
    {
        auto& providerService = getService<ProviderService>();

        Data::DecoderInfo decoder{
            .id = "decoder.image.ico",
            .types = Data::DataType::make(
                MOSAIC_TYPE_ID(Data::Image),
                {
                    "ico",
                    "cur",
                }),
            .create = []()
            {
                return std::make_shared<IcoImageDecoder>();
            },
            .detector = detectIcoImage,
        };

        providerService.registerProvider<DataProvider>(
            this,
            decoder);

        return true;
    }

    void IcoImageModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::Ico::IcoImageModule, IcoImageModule)
