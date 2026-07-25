#include "IcnsImageModule.hpp"
#include "IcnsImageDecoder.hpp"
#include "IcnsImageDetector.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Providers/DataProvider.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

namespace Mosaic::Icns
{
    bool IcnsImageModule::initialize()
    {
        auto& providerService = getService<ProviderService>();

        Data::DecoderInfo info{
            .id = "decoder.image.icns",
            .types = Data::DataType::make(
                MOSAIC_TYPE_ID(Mosaic::Data::Image),
                {"icns"}),
            .create = []()
            {
                return Mosaic::makeShared<IcnsImageDecoder>();
            },
            .detector = icnsImageDetector,
        };

        providerService.registerProvider<DataProvider>(this, info);
        return true;
    }

    void IcnsImageModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::Icns::IcnsImageModule, IcnsImageModule)
