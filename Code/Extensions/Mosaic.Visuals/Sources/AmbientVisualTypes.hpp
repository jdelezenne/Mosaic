#pragma once

#include "Mosaic/Core/TypeInfo/TypeInfo.hpp"
#include "Mosaic/Extensions/Extension.hpp"
#include "Mosaic/Services/Service.hpp"
#include "Mosaic/UI/Common.hpp"

namespace Mosaic
{
    enum class EffectRenderMode
    {
        None,
        Background,
        Foreground,
    };

    /// @brief Convert string to EffectRenderMode enum
    static inline EffectRenderMode stringToEffectRenderMode(String const& str)
    {
        if (str == "None")
        {
            return EffectRenderMode::None;
        }
        else if (str == "Background")
        {
            return EffectRenderMode::Background;
        }
        else if (str == "Foreground")
        {
            return EffectRenderMode::Foreground;
        }
        else
        {
            return EffectRenderMode::None;
        }
    }

    /// @brief Convert EffectRenderMode enum to string
    static inline String effectRenderModeToString(EffectRenderMode mode)
    {
        switch (mode)
        {
            case EffectRenderMode::None:
                return "None";
            case EffectRenderMode::Background:
                return "Background";
            case EffectRenderMode::Foreground:
                return "Foreground";
            default:
                return "None";
        }
    }

    /// @brief Get all EffectRenderMode strings
    static inline Vector<std::string> getAllEffectRenderModeStrings()
    {
        return {"None", "Background", "Foreground"};
    }

    /// @brief Interface for all effects
    class AmbientVisual
    {
    public:
        virtual ~AmbientVisual() = default;

        virtual bool initialize()
        {
            return true;
        }

        virtual void finalize()
        {
        }

        virtual void update([[maybe_unused]] ImVec2 const& desiredSize)
        {
        }

        virtual void render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size) = 0;
    };

    /// @brief Factory function type for creating effects
    using EffectFactory = std::function<std::unique_ptr<AmbientVisual>()>;
}
