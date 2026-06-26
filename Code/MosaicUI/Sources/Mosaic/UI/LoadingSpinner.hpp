#pragma once

#include "Mosaic/UI/Common.hpp"

namespace Mosaic
{
    /// @brief Style of loading animation to display
    enum class SpinnerStyle
    {
        RotatingDots, ///< VSCode-style rotating dots with fading
        SpinningArc, ///< Partial circle that rotates
        TypingDots, ///< Three horizontal dots that appear sequentially (AI chat style)
    };

    /// @brief Procedural loading spinner for busy states
    ///
    /// Provides smooth, scalable loading animations that integrate with the theme system.
    /// Supports multiple animation styles and is designed to be lightweight and reusable.
    class LoadingSpinner final
    {
    private:
        SpinnerStyle style = SpinnerStyle::RotatingDots;
        float animationTime = 0.0f;
        double lastUpdateTime = 0.0;
        float speed = 2.0f; // Rotations per second

        // Rotating dots configuration
        int dotCount = 8;
        float dotRadius = 2.0f;

        // Spinning arc configuration
        float arcThickness = 3.0f;
        float arcLength = 1.5f; // Length in radians (about 86 degrees)

        // Typing dots configuration
        float dotSpacing = 8.0f; // Horizontal spacing between dots
        float typingCycleDuration = 1.5f; // Full cycle duration in seconds

    public:
        LoadingSpinner() = default;
        explicit LoadingSpinner(SpinnerStyle spinnerStyle);

        /// @brief Update animation timing
        void update();

        /// @brief Render the spinner at the specified location
        /// @param center Center position for the spinner
        /// @param radius Overall radius of the spinner
        void render(ImVec2 const& center, float radius) const;

        /// @brief Render the spinner with custom color
        /// @param center Center position for the spinner
        /// @param radius Overall radius of the spinner
        /// @param color Color to use for the spinner elements
        void render(ImVec2 const& center, float radius, ImU32 color) const;

        /// @brief Set the animation style
        /// @param spinnerStyle Style to use for animation
        void setStyle(SpinnerStyle spinnerStyle);

        /// @brief Get the current animation style
        /// @return Current spinner style
        SpinnerStyle getStyle() const;

        /// @brief Set animation speed
        /// @param rotationsPerSecond Speed in rotations per second (default: 2.0)
        void setSpeed(float rotationsPerSecond);

        /// @brief Configure rotating dots parameters
        /// @param count Number of dots (default: 8)
        /// @param radius Radius of individual dots (default: 2.0)
        void setDotsConfiguration(int count, float radius);

        /// @brief Configure spinning arc parameters
        /// @param thickness Line thickness (default: 3.0)
        /// @param length Arc length in radians (default: 1.5)
        void setArcConfiguration(float thickness, float length);

        /// @brief Configure typing dots parameters
        /// @param spacing Horizontal spacing between dots (default: 8.0)
        /// @param cycleDuration Full animation cycle duration in seconds (default: 1.5)
        void setTypingDotsConfiguration(float spacing, float cycleDuration);

    private:
        void renderRotatingDots(ImVec2 const& center, float radius, ImU32 color) const;
        void renderSpinningArc(ImVec2 const& center, float radius, ImU32 color) const;
        void renderTypingDots(ImVec2 const& center, float radius, ImU32 color) const;
        ImU32 getDefaultColor() const;
    };

    /// @brief Convenience function to render a loading spinner inline
    /// @param label Unique label for the spinner state
    /// @param center Center position
    /// @param radius Spinner radius
    /// @param style Animation style to use
    void renderLoadingSpinner(char const* label, ImVec2 const& center, float radius, SpinnerStyle style = SpinnerStyle::RotatingDots);
}
