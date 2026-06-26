#include "FFmpegModule.hpp"
#include "FFmpegVideoDecoder.hpp"

#include "Mosaic/Builtins/Data/Video.hpp"
#include "Mosaic/Providers/DataProvider.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

extern "C"
{
#include <libavformat/avformat.h>
}

namespace Mosaic
{
    bool FFmpegModule::initialize()
    {
        MOSAIC_REQUIRE_SERVICE(providerService, ProviderService);

        Data::DecoderInfo info{
            .id = "decoder.video.ffmpeg",
            .types = Data::DataType::make(
                MOSAIC_TYPE_ID(Data::Video),
                {"mp4", "mov", "mkv", "webm", "avi", "mpg", "mpeg", "m3u8"}),
            .create = []()
            {
                return std::make_shared<FFmpegVideoDecoder>();
            },
        };
        providerService.registerProvider<DataProvider>(this, info);

        avformat_network_init();
        return true;
    }

    void FFmpegModule::finalize()
    {
        avformat_network_deinit();
    }
}

MOSAIC_MODULE(Mosaic::FFmpegModule, FFmpegModule)
