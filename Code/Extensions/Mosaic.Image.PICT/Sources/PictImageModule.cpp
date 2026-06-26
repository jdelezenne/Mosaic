#include "PictImageModule.hpp"
#include "PictImageDecoder.hpp"
#include "PictImageDetector.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Providers/DataProvider.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

namespace Mosaic::Pict
{
    bool PictImageModule::initialize()
    {
        auto& providerService = getService<ProviderService>();
        
        Data::DecoderInfo decoder{
            .id = "decoder.image.pict",
            .types = Data::DataType::make(
                MOSAIC_TYPE_ID(Data::Image),
                {
                    "pict",
                    "pct",
                    "pic",
                }),
            .create = []()
            {
                return std::make_shared<PictImageDecoder>();
            },
            .detector = pictImageDetector,
        };
        
        providerService.registerProvider<DataProvider>(
            this,
            decoder);
        
        return true;
    }
    
    void PictImageModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::Pict::PictImageModule, PictImageModule)

