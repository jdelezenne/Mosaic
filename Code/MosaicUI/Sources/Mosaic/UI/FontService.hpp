#pragma once

#include "Mosaic/UI/Common.hpp"

namespace Mosaic::UI
{
    /// @brief Service for managing application fonts
    class FontService final
    {
    private:
        ImFont* defaultFont = nullptr;
        ImFont* boldFont = nullptr;
        ImFont* italicFont = nullptr;
        ImFont* monospaceFont = nullptr;

    public:
        FontService() = default;
        ~FontService() = default;

        MOSAIC_NON_COPYABLE_NON_MOVABLE(FontService)

        /// @brief Initialize with fonts
        /// @param defaultFont The default application font
        /// @param boldFont The bold font
        /// @param italicFont The italic font
        /// @param monospaceFont The monospace font
        void initialize(ImFont* defaultFont, ImFont* boldFont, ImFont* italicFont, ImFont* monospaceFont);

        /// @brief Get the default font
        /// @return Pointer to the default ImFont, or nullptr if not set
        ImFont* getDefaultFont() const
        {
            return defaultFont;
        }

        /// @brief Get the bold font
        /// @return Pointer to the bold ImFont, or nullptr if not set
        ImFont* getBoldFont() const
        {
            return boldFont;
        }

        /// @brief Get the italic font
        /// @return Pointer to the italic ImFont, or nullptr if not set
        ImFont* getItalicFont() const
        {
            return italicFont;
        }

        /// @brief Get the monospace font
        /// @return Pointer to the monospace ImFont, or nullptr if not set
        ImFont* getMonospaceFont() const
        {
            return monospaceFont;
        }
    };
}
