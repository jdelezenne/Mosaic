#pragma once

#include "Mosaic/Core/ColorConversion.hpp"
#include "Mosaic/UI/Common.hpp"

namespace Mosaic::UI
{
    /// @brief Convert Mosaic::Color to ImGui ImVec4
    /// @param color Source color with exact integer RGB values
    /// @return ImGui color vector (RGBA float 0.0-1.0)
    ImVec4 toImVec4(Mosaic::Color const& color);

    /// @brief Convert Mosaic::Color to ImGui ImU32
    /// @param color Source color with exact integer RGB values
    /// @return ImGui packed 32-bit color
    ImU32 toImU32(Mosaic::Color const& color);

    /// @brief Convert ImGui ImVec4 to Mosaic::Color
    /// @param imguiColor ImGui color vector
    /// @return Core color with exact integer RGB values
    Mosaic::Color fromImVec4(ImVec4 const& imguiColor);

    /// @brief Convert ImGui ImU32 to Mosaic::Color
    /// @param imguiColor ImGui packed color
    /// @return Core color with exact integer RGB values
    Mosaic::Color fromImU32(ImU32 imguiColor);
}
