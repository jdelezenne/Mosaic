#include "ChatViewModule.hpp"
#include "ChatSettingsRenderers.hpp"
#include "Mosaic/UI/SettingsRendererProvider.hpp"
#include "ChatView.hpp"

#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/KeybindingProvider.hpp"
#include "Mosaic/UI/ViewProvider.hpp"

namespace Mosaic
{
    bool ChatViewModule::initialize()
    {
        auto service = tryGetService<ProviderService>();
        if (service != nullptr)
        {
            Vector<UI::SettingsRendererInfo> infos;
            infos.append({"ai.chat.llmProviderSelection", ChatSettingsRenderers::renderLlmProviderSelection});
            infos.append({"ai.chat.ttsProviderSelection", ChatSettingsRenderers::renderTtsProviderSelection});
            service->registerProvider<UI::SettingsRendererProvider>(this, std::move(infos));
        }

        MOSAIC_WITH_REQUIRE_SERVICE(ProviderService,
                                    UI::ToolViewInfo viewInfo{
                                        .id = "tool.aiChat",
                                        .title = "AI Chat",
                                        .icon = "🤖",
                                        .description = "Chat with an AI model",
                                        .createView = []()
        {
            return std::make_unique<ChatView>();
        }};

                                    service->registerProvider<UI::ViewProvider>(this, viewInfo);

                                    UI::KeybindingInfo keybinding{"views." + viewInfo.id, {UI::KeyCode::F8}, "Show AI chat", "AI Chat"};
                                    service->registerProvider<UI::KeybindingProvider>(this, keybinding););
        return true;
    }

    void ChatViewModule::finalize()
    {
        
    }
}

MOSAIC_MODULE(Mosaic::ChatViewModule, ChatViewModule)
