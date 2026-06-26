#include "PcxImageModule.hpp"
#include "PcxImageDecoder.hpp"
#include "PcxImageDetector.hpp"
#include "PcxImageEncoder.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Providers/DataProvider.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

namespace Mosaic::Pcx
{
    bool PcxImageModule::initialize()
    {
        auto& providerService = getService<ProviderService>();
        
        Data::DecoderInfo decoder{
            .id = "decoder.image.pcx",
            .types = Data::DataType::make(
                MOSAIC_TYPE_ID(Data::Image),
                {
                    "pcx",
                }),
            .create = []()
            {
                return std::make_shared<PcxImageDecoder>();
            },
            .detector = pcxImageDetector,
        };

        Data::EncoderInfo encoder{
            .id = "encoder.image.pcx",
            .types = Data::DataType::make(
                MOSAIC_TYPE_ID(Data::Image),
                {
                    "pcx",
                }),
            .create = []()
            {
                return std::make_unique<PcxImageEncoder>();
            },
        };
        
        providerService.registerProvider<DataProvider>(
            this,
            decoder,
            encoder);
        
        return true;
    }
    
    void PcxImageModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::Pcx::PcxImageModule, PcxImageModule)
