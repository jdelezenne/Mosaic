#include "DictionaryModule.hpp"
#include "DictionaryView.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/ViewProvider.hpp"

namespace Mosaic
{
    bool DictionaryModule::initialize()
    {
        MOSAIC_WITH_REQUIRE_SERVICE(ProviderService,
                                    UI::ToolViewInfo dictionaryViewInfo{
                                        .id = "tool.dictionary",
                                        .title = "Dictionary",
                                        .icon = "📖",
                                        .description = "Look up definitions and synonyms",
                                        .createView = []()
        {
            return std::make_unique<DictionaryView>();
        }};

                                    service->registerProvider<UI::ViewProvider>(this, dictionaryViewInfo););
        return true;
    }

    void DictionaryModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::DictionaryModule, DictionaryModule)


