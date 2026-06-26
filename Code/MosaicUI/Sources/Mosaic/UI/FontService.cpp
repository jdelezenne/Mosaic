#include "Mosaic/UI/FontService.hpp"

namespace Mosaic::UI
{
    void FontService::initialize(ImFont* defaultFont, ImFont* boldFont, ImFont* italicFont, ImFont* monospaceFont)
    {
        this->defaultFont = defaultFont;
        this->boldFont = boldFont;
        this->italicFont = italicFont;
        this->monospaceFont = monospaceFont;
    }
}
