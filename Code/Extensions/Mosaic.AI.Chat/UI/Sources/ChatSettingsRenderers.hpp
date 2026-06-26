#pragma once

#include "Mosaic/UI/SettingsRendererRegistry.hpp"

namespace Mosaic
{
    /// @brief Custom settings renderers for Chat extension
    class ChatSettingsRenderers final
    {
    public:
        /// @brief Register all custom chat settings renderers
        static void registerRenderers();

        /// @brief Unregister all custom chat settings renderers
        static void unregisterRenderers();

        /// @brief Custom renderer for LLM provider selection
        static bool renderLlmProviderSelection(SettingDefinition const& setting, SettingRenderContext const& context);

        /// @brief Custom renderer for TTS provider selection  
        static bool renderTtsProviderSelection(SettingDefinition const& setting, SettingRenderContext const& context);
    };
}
