#include "PalettesModule.hpp"
#include "ActPaletteDecoder.hpp"
#include "AsePaletteDecoder.hpp"
#include "GplPaletteDecoder.hpp"
#include "JascPalDecoder.hpp"
#include "PaletteDetectors.hpp"
#include "WindowsPalDecoder.hpp"

#include "Mosaic/Builtins/Data/Palette.hpp"
#include "Mosaic/Providers/DataProvider.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

namespace Mosaic::Palettes
{
    bool PalettesModule::initialize()
    {
        auto& providerService = getService<ProviderService>();

        Data::DecoderInfo aseDecoder{
            .id = "decoder.palette.ase",
            .types = Data::DataType::make(MOSAIC_TYPE_ID(Data::Palette), {"ase"}),
            .create =
                []()
            {
                return Mosaic::makeShared<AsePaletteDecoder>();
            },
            .detector = asePaletteDetector,
        };

        Data::DecoderInfo actDecoder{
            .id = "decoder.palette.act",
            .types = Data::DataType::make(MOSAIC_TYPE_ID(Data::Palette), {"act"}),
            .create =
                []()
            {
                return Mosaic::makeShared<ActPaletteDecoder>();
            },
            .detector = actPaletteDetector,
        };

        Data::DecoderInfo gplDecoder{
            .id = "decoder.palette.gpl",
            .types = Data::DataType::make(MOSAIC_TYPE_ID(Data::Palette), {"gpl"}),
            .create =
                []()
            {
                return Mosaic::makeShared<GplPaletteDecoder>();
            },
            .detector = gplPaletteDetector,
        };

        Data::DecoderInfo jascPalDecoder{
            .id = "decoder.palette.jascpal",
            .types = Data::DataType::make(MOSAIC_TYPE_ID(Data::Palette), {"pal"}),
            .create =
                []()
            {
                return Mosaic::makeShared<JascPalDecoder>();
            },
            .detector = jascPalDetector,
        };

        Data::DecoderInfo windowsPalDecoder{
            .id = "decoder.palette.windowspal",
            .types = Data::DataType::make(MOSAIC_TYPE_ID(Data::Palette), {"pal"}),
            .create =
                []()
            {
                return Mosaic::makeShared<WindowsPalDecoder>();
            },
            .detector = windowsPalDetector,
        };

        providerService.registerProvider<DataProvider>(this, aseDecoder);
        providerService.registerProvider<DataProvider>(this, actDecoder);
        providerService.registerProvider<DataProvider>(this, gplDecoder);
        providerService.registerProvider<DataProvider>(this, jascPalDecoder);
        providerService.registerProvider<DataProvider>(this, windowsPalDecoder);

        return true;
    }

    void PalettesModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::Palettes::PalettesModule, PalettesModule)
