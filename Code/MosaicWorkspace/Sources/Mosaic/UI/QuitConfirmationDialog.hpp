#pragma once

#include "Mosaic/Core/Core.hpp"
#include "Mosaic/UI/ImageCache.hpp"

namespace Mosaic::UI
{
    class QuitConfirmationDialog final
    {
    private:
        bool dontShowAgain = false;

    public:
        QuitConfirmationDialog();
        ~QuitConfirmationDialog();

        // Returns true if the user confirmed to quit, false otherwise
        // The showDialog parameter will be set to false if the dialog should be closed
        bool render(bool& showDialog, ImageCache* imageCache);

        // Get the state of the "don't show again" checkbox
        bool getDontShowAgain() const
        {
            return dontShowAgain;
        }
    };
}
