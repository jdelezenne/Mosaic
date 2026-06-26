#include "ArchiveLibModule.hpp"
#include "LibArchiveDecoder.hpp"

#include "Mosaic/Builtins/Data/Archive.hpp"
#include "Mosaic/Data/Decoder.hpp"
#include "Mosaic/Providers/DataProvider.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

namespace Mosaic
{
    bool ArchiveLibModule::initialize()
    {
        MOSAIC_REQUIRE_SERVICE(providerService, ProviderService);

        Data::DecoderInfo info{
            .id = "decoder.archive.libarchive",
            .types = Data::DataType::make(
                Mosaic::getTypeId<Mosaic::Data::Archive>(),
                {
                    Data::FileExtension{"zip"},
                    Data::FileExtension{"tar"},
                    Data::FileExtension{"gz"},
                    Data::FileExtension{"tgz"},
                    Data::FileExtension{"txz"},
                    Data::FileExtension{"7z"},
                    Data::FileExtension{"rar"},
                    Data::FileExtension{"iso"},
                }),
            .create = []()
            {
                return std::make_shared<LibArchiveDecoder>();
            },
        };

        providerService.registerProvider<DataProvider>(this, info);
        return true;
    }

    void ArchiveLibModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::ArchiveLibModule, ArchiveLibModule)
