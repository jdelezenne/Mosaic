#pragma once

#include "Mosaic/Core/Foundation.hpp"

namespace Mosaic
{
    class ImageCache;

    class SplashWindow
    {
    private:
        static constexpr double FadeDuration = 0.5; // seconds

        String currentStatus;
        float progress = 0.0f;
        bool fadeOut = false;
        float fadeAlpha = 1.0f;
        double fadeStartTime = 0.0;

    public:
        SplashWindow();
        ~SplashWindow();

        // Update the progress and status text
        void setProgress(float progress, String const& status);

        // Start fade out animation
        void startFadeOut();

        // Returns true if splash is still visible, false when fully faded out
        bool render(ImageCache* imageCache);

        // Check if splash should still be displayed
        bool isVisible() const;
    };
}
