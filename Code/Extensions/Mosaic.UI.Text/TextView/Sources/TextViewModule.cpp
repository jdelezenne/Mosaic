#include "TextViewModule.hpp"

#include "TextView.hpp"

#include "Mosaic/Builtins/Data/Text.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/PreviewProvider.hpp"
#include "Mosaic/UI/ViewProvider.hpp"
#include "TextPreviewPanel.hpp"

namespace Mosaic
{
    bool TextViewModule::initialize()
    {
        MOSAIC_REQUIRE_SERVICE(providerService, ProviderService);

        UI::DocumentViewInfo viewInfo{
            .id = "document.text",
            .title = "Text",
            .icon = "📝",
            .description = "View plain text files",
            .supportedTypes = {MOSAIC_TYPE_ID(Data::Text)},
            .createView = []()
            {
                return std::unique_ptr<UI::View>(std::make_unique<TextView>());
            }};

        UI::PreviewProviderInfo previewInfo{
            .id = "preview.text",
            .supportedTypes = {
                MOSAIC_TYPE_ID(Data::Text),
                MOSAIC_TYPE_ID(String),
            },
            .create = []()
            {
                return std::make_unique<UI::TextPreviewPanel>();
            }};

        providerService.registerProvider<UI::ViewProvider>(
            this,
            Vector<UI::ToolViewInfo>{},
            Vector<UI::DocumentViewInfo>{viewInfo},
            Vector<UI::PreviewProviderInfo>{previewInfo});
        return true;
    }

    void TextViewModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::TextViewModule, TextViewModule)
