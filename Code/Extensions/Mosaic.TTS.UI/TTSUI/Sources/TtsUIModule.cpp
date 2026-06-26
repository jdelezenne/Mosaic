#include "TtsUIModule.hpp"
#include "TtsView.hpp"

#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/ViewProvider.hpp"

namespace Mosaic
{
    bool TTSUIModule::initialize()
    {
        MOSAIC_WITH_REQUIRE_SERVICE(ProviderService,
                                    UI::ToolViewInfo viewInfo{
                                        .id = "tool.tts",
                                        .title = "Text-to-Speech",
                                        .icon = "🔊",
                                        .description = "Generate speech from text using TTS engines",
                                        .createView = []()
        {
            return std::make_unique<TTSView>();
        }};

                                    service->registerProvider<UI::ViewProvider>(this, viewInfo););
        return true;
    }

    void TTSUIModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::TTSUIModule, TTSUIModule)
