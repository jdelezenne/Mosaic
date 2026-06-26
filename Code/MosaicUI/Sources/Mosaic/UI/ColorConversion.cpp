#include "Mosaic/UI/ColorConversion.hpp"

namespace Mosaic::UI
{
    ImVec4 toImVec4(Mosaic::Color const& color)
    {
        return ImVec4(color.red / 255.0f, color.green / 255.0f, color.blue / 255.0f, color.alpha / 255.0f);
    }

    ImU32 toImU32(Mosaic::Color const& color)
    {
        return IM_COL32(color.red, color.green, color.blue, color.alpha);
    }

    Mosaic::Color fromImVec4(ImVec4 const& imguiColor)
    {
        return Mosaic::Color(
            static_cast<uint8>(imguiColor.x * 255.0f),
            static_cast<uint8>(imguiColor.y * 255.0f),
            static_cast<uint8>(imguiColor.z * 255.0f),
            static_cast<uint8>(imguiColor.w * 255.0f));
    }

    Mosaic::Color fromImU32(ImU32 imguiColor)
    {
        return Mosaic::Color(
            static_cast<uint8>((imguiColor >> IM_COL32_R_SHIFT) & 0xFF),
            static_cast<uint8>((imguiColor >> IM_COL32_G_SHIFT) & 0xFF),
            static_cast<uint8>((imguiColor >> IM_COL32_B_SHIFT) & 0xFF),
            static_cast<uint8>((imguiColor >> IM_COL32_A_SHIFT) & 0xFF));
    }
}
