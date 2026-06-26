#include "AsepriteImageModule.hpp"
#include "AsepriteImageDecoder.hpp"
#include "AsepriteImageDetector.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Providers/DataProvider.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

namespace Mosaic::Aseprite
{
    bool AsepriteImageModule::initialize()
    {
        auto& providerService = getService<ProviderService>();

        Data::DecoderInfo decoder{
            .id = "decoder.image.aseprite",
            .types = Data::DataType::make(
                MOSAIC_TYPE_ID(Data::Image),
                {
                    "aseprite",
                    "ase",
                }),
            .create = []()
            {
                return std::make_shared<AsepriteImageDecoder>();
            },
            .detector = asepriteImageDetector,
        };

        providerService.registerProvider<DataProvider>(
            this,
            decoder);

        return true;
    }

    void AsepriteImageModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::Aseprite::AsepriteImageModule, AsepriteImageModule)

