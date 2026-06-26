#include "LzmaModule.hpp"
#include "LzmaDecoder.hpp"
#include "XzDecoder.hpp"

#include "Mosaic/Builtins/Data/Archive.hpp"
#include "Mosaic/Data/Decoder.hpp"
#include "Mosaic/Providers/DataProvider.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

namespace Mosaic
{
    bool LzmaModule::initialize()
    {
        MOSAIC_REQUIRE_SERVICE(providerService, ProviderService);

        Data::DecoderInfo info{
            .id = "decoder.archive.lzma",
            .types = Data::DataType::make(
                Mosaic::getTypeId<Mosaic::Data::Archive>(),
                {"lzma"}),
            .create = []()
            {
                return std::make_shared<LzmaDecoder>();
            },
        };

        Data::DecoderInfo infoXz{
            .id = "decoder.archive.xz",
            .types = Data::DataType::make(
                Mosaic::getTypeId<Mosaic::Data::Archive>(),
                {"xz"}),
            .create = []()
            {
                return std::make_shared<XzDecoder>();
            },
        };

        providerService.registerProvider<DataProvider>(this, Vector<Data::DecoderInfo>{info, infoXz});
        return true;
    }

    void LzmaModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::LzmaModule, LzmaModule)
