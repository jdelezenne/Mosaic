#pragma once

#include "Mosaic/UI/DocumentView.hpp"

#include <chrono>

namespace Mosaic
{
    class EyesView final : public UI::ToolView
    {
    private:
        // Eye configuration
        bool useFixedSize;
        int customWidth;
        int customHeight;
        ImVec4 eyeColor;
        ImVec4 pupilColor;
        ImVec4 irisColor;

        // Animation state
        ImVec2 mousePosition;
        bool mousePositionValid;
        std::chrono::steady_clock::time_point lastUpdateTime;

        // Eye animation data
        struct EyeData
        {
            ImVec2 position;
            ImVec2 pupilOffset;
            ImVec2 targetPupilOffset;
            float blinkTimer;
            bool isBlinking;
        };

        Vector<EyeData> eyes;

        // UI constants
        static constexpr float DefaultEyeRadius = 60.0f;
        static constexpr float MinEyeRadius = 30.0f;
        static constexpr float MaxEyeRadius = 150.0f;
        static constexpr float EyePadding = 20.0f;
        static constexpr float DefaultFixedWidth = 300.0f;
        static constexpr float DefaultFixedHeight = 200.0f;

        // Animation constants
        static constexpr float EyeSpacing = 20.0f;
        static constexpr float PupilSizeRatio = 0.3f;
        static constexpr float IrisSizeRatio = 0.6f;
        static constexpr float MaxPupilDistance = 0.7f;
        static constexpr float SmoothingFactor = 0.15f;
        static constexpr float BlinkChance = 0.001f;
        static constexpr float BlinkDuration = 0.15f;

        // Dynamic sizing
        float currentEyeRadius;

    public:
        EyesView();
        ~EyesView() override;

        bool initialize() override;
        void finalize() override;
        protected:
    void renderContent() override;
        void renderToolBar() override;

    private:
        // Rendering methods
        void renderEyes();
        void renderEye(EyeData const& eyeData, float eyeRadius);

        // Animation methods
        void updateEyePositions();
        void updateMousePosition();
        void updateBlinking(EyeData& eyeData, float deltaTime);
        ImVec2 calculatePupilTarget(ImVec2 const& eyeCenter, ImVec2 const& mousePos, float eyeRadius);

        // Settings
        void loadSettings();
        void onSettingsButtonClicked();

        // Sizing utilities
        void calculateDynamicSizing(ImVec2 const& availableSize);
        ImVec2 getConstrainedWindowSize(ImVec2 const& availableSize) const;

        // Utility methods
        void initializeEyes();
        float getTime() const;
    };
}
