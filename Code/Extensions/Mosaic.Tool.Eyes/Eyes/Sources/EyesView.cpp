#include "EyesView.hpp"

#include "Mosaic/Core/ColorConstants.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/UI/ColorConversion.hpp"
#include "Mosaic/UI/ToolBarLayout.hpp"
#include "Mosaic/UI/ViewService.hpp"

#include <cmath>
#include <random>

namespace Mosaic
{
    EyesView::EyesView()
        : ToolView(UI::ViewLayoutFlags::None), useFixedSize(true)
        , customWidth(300)
        , customHeight(200)
        , mousePositionValid(false)
        , lastUpdateTime(std::chrono::steady_clock::now())
        , currentEyeRadius(DefaultEyeRadius)
    {
        loadSettings();
        initializeEyes();
    }

    EyesView::~EyesView() = default;

    bool EyesView::initialize()
    {
        loadSettings();
        initializeEyes();
        return true;
    }

    void EyesView::finalize()
    {
    }

    void EyesView::renderContent()
    {
        // Update settings each frame in case they changed
        loadSettings();

        // Get available space and determine window size
        ImVec2 const availableSize = ImGui::getContentSize();
        ImVec2 const constrainedSize = getConstrainedWindowSize(availableSize);

        // Set window size based on settings
        if (useFixedSize)
        {
            ImGui::setWindowSize(ImVec2(DefaultFixedWidth, DefaultFixedHeight), ImGui::Cond::FirstUseEver);
            calculateDynamicSizing(ImVec2(DefaultFixedWidth, DefaultFixedHeight));
        }
        else
        {
            ImGui::setWindowSize(constrainedSize, ImGui::Cond::FirstUseEver);
            calculateDynamicSizing(availableSize);
        }

        // Update mouse position and animations
        updateMousePosition();
        updateEyePositions();

        renderToolBar();

        ImGui::spacing();
        renderEyes();
    }

    void EyesView::renderEyes()
    {
        ImVec2 const windowSize = ImGui::getContentSize();

        // Ensure we have exactly 2 eyes
        if (eyes.getCount() != 2)
        {
            initializeEyes();
        }

        // Update eye positions based on window size
        float const totalWidth = (currentEyeRadius * 2 + EyeSpacing) + (currentEyeRadius * 2);
        float const startX = (windowSize.x - totalWidth) * 0.5f;
        float const centerY = windowSize.y * 0.5f;

        // Position the two eyes
        eyes[0].position = ImVec2(
            ImGui::GetCursorScreenPos().x + startX + currentEyeRadius,
            ImGui::GetCursorScreenPos().y + centerY);
        eyes[1].position = ImVec2(
            ImGui::GetCursorScreenPos().x + startX + currentEyeRadius * 2 + EyeSpacing + currentEyeRadius,
            ImGui::GetCursorScreenPos().y + centerY);

        // Render each eye
        for (auto const& eyeData : eyes)
        {
            renderEye(eyeData, currentEyeRadius);
        }

        // Reserve space for the eyes
        ImGui::dummy(ImVec2(totalWidth, currentEyeRadius * 2));
    }

    void EyesView::renderEye(EyeData const& eyeData, float eyeRadius)
    {
        using namespace Mosaic::UI;
        ImDrawList* drawList = ImGui::GetWindowDrawList();

        ImVec2 const eyeCenter = eyeData.position;

        // Calculate sizes
        float const irisRadius = eyeRadius * IrisSizeRatio;
        float const pupilRadius = eyeRadius * PupilSizeRatio;

        // Calculate actual pupil position
        ImVec2 const pupilCenter = ImVec2(
            eyeCenter.x + eyeData.pupilOffset.x,
            eyeCenter.y + eyeData.pupilOffset.y);

        // Eye white (sclera)
        drawList->AddCircleFilled(eyeCenter, eyeRadius, toImU32(fromImVec4(eyeColor)), 32);
        drawList->AddCircle(eyeCenter, eyeRadius, toImU32(fromImVec4(ImVec4(0.8f, 0.8f, 0.8f, 1.0f))), 32, 1.0f);

        if (!eyeData.isBlinking)
        {
            // Iris
            drawList->AddCircleFilled(pupilCenter, irisRadius, toImU32(fromImVec4(irisColor)), 24);

            // Pupil
            drawList->AddCircleFilled(pupilCenter, pupilRadius, toImU32(fromImVec4(pupilColor)), 16);

            // Small highlight on pupil
            ImVec2 const highlightPos = ImVec2(
                pupilCenter.x - pupilRadius * 0.3f,
                pupilCenter.y - pupilRadius * 0.3f);
            drawList->AddCircleFilled(highlightPos, pupilRadius * 0.25f, toImU32(fromImVec4(ImVec4(1.0f, 1.0f, 1.0f, 0.8f))), 8);
        }
        else
        {
            // Draw closed eye (horizontal line)
            ImVec2 const lineStart = ImVec2(eyeCenter.x - eyeRadius * 0.8f, eyeCenter.y);
            ImVec2 const lineEnd = ImVec2(eyeCenter.x + eyeRadius * 0.8f, eyeCenter.y);
            drawList->AddLine(lineStart, lineEnd, toImU32(fromImVec4(ImVec4(0.3f, 0.3f, 0.3f, 1.0f))), 3.0f);
        }
    }

    void EyesView::updateEyePositions()
    {
        float const currentTime = getTime();
        float const deltaTime = currentTime - std::chrono::duration<float>(lastUpdateTime.time_since_epoch()).count();
        lastUpdateTime = std::chrono::steady_clock::now();

        for (auto& eyeData : eyes)
        {
            // Update blinking
            updateBlinking(eyeData, deltaTime);

            if (mousePositionValid)
            {
                // Calculate target pupil position
                eyeData.targetPupilOffset = calculatePupilTarget(eyeData.position, mousePosition, currentEyeRadius);
            }
            else
            {
                // No mouse position, center the pupils
                eyeData.targetPupilOffset = ImVec2(0, 0);
            }

            // Smooth interpolation to target
            eyeData.pupilOffset.x += (eyeData.targetPupilOffset.x - eyeData.pupilOffset.x) * SmoothingFactor;
            eyeData.pupilOffset.y += (eyeData.targetPupilOffset.y - eyeData.pupilOffset.y) * SmoothingFactor;
        }
    }

    void EyesView::updateMousePosition()
    {
        ImGuiIO const& io = ImGui::GetIO();

        // Always get the global mouse position within the application window
        mousePosition = io.MousePos;

        // Check if mouse is within the main application viewport
        ImGuiViewport const* mainViewport = ImGui::GetMainViewport();
        if (mainViewport != nullptr)
        {
            ImVec2 const viewportMin = mainViewport->Pos;
            ImVec2 const viewportMax = ImVec2(
                mainViewport->Pos.x + mainViewport->Size.x,
                mainViewport->Pos.y + mainViewport->Size.y);

            mousePositionValid = (mousePosition.x >= viewportMin.x &&
                                  mousePosition.x <= viewportMax.x &&
                                  mousePosition.y >= viewportMin.y &&
                                  mousePosition.y <= viewportMax.y);
        }
        else
        {
            // Fallback: assume mouse is valid if we have a position
            mousePositionValid = true;
        }
    }

    void EyesView::updateBlinking(EyeData& eyeData, float deltaTime)
    {
        static std::random_device rd;
        static std::mt19937 gen(rd());
        static std::uniform_real_distribution<float> dis(0.0f, 1.0f);

        if (!eyeData.isBlinking)
        {
            // Random chance to start blinking
            if (dis(gen) < BlinkChance)
            {
                eyeData.isBlinking = true;
                eyeData.blinkTimer = 0.0f;
            }
        }
        else
        {
            // Update blink timer
            eyeData.blinkTimer += deltaTime;
            if (eyeData.blinkTimer >= BlinkDuration)
            {
                eyeData.isBlinking = false;
                eyeData.blinkTimer = 0.0f;
            }
        }
    }

    ImVec2 EyesView::calculatePupilTarget(ImVec2 const& eyeCenter, ImVec2 const& mousePos, float eyeRadius)
    {
        // Calculate direction from eye to mouse
        ImVec2 direction = ImVec2(mousePos.x - eyeCenter.x, mousePos.y - eyeCenter.y);

        // Calculate distance
        float const distance = std::sqrt(direction.x * direction.x + direction.y * direction.y);

        if (distance < 1.0f)
        {
            return ImVec2(0, 0);  // Mouse is at eye center
        }

        // Normalize direction
        direction.x /= distance;
        direction.y /= distance;

        // Limit pupil movement to within the eye
        float const maxDistance = eyeRadius * MaxPupilDistance;
        float const clampedDistance = std::min(distance * 0.1f, maxDistance);

        return ImVec2(direction.x * clampedDistance, direction.y * clampedDistance);
    }

    void EyesView::renderToolBar()
    {
        if (UI::Toolbar::ToolbarScope toolbar{"EyesToolBar"})
        {
            UI::Toolbar::rowWithRightButtons(
                []()
                {
                },
                [](float)
                {
                },
                {"⚙ Settings##EyesSettings"},
                [this]()
                {
                    if (ImGui::button("⚙ Settings##EyesSettings"))
                    {
                        onSettingsButtonClicked();
                    }
                });
        }
    }

    void EyesView::loadSettings()
    {
        useFixedSize = ExtensionSettings::get<bool>("useFixedSize");
        customWidth = ExtensionSettings::get<int>("customWidth");
        customHeight = ExtensionSettings::get<int>("customHeight");

        eyeColor = UI::toImVec4(ExtensionSettings::get<Color>("eyeColor"));
        pupilColor = UI::toImVec4(ExtensionSettings::get<Color>("pupilColor"));
        irisColor = UI::toImVec4(ExtensionSettings::get<Color>("irisColor"));
    }

    void EyesView::onSettingsButtonClicked()
    {
        MOSAIC_LOG_INFO("Eyes", "Opening eyes settings for extension: Tool.Eyes");

        UI::ViewService* viewService = MOSAIC_SERVICE(UI::ViewService);
        if (viewService)
        {
            MOSAIC_LOG_INFO("Eyes", "Opening settings with category: Tool.Eyes");
            viewService->openViewWith("tool.settings", "Tool.Eyes");
        }
        else
        {
            MOSAIC_LOG_WARNING("Eyes", "ViewService not available");
        }
    }

    void EyesView::initializeEyes()
    {
        eyes.removeAll();
        eyes.resize(2);  // Always exactly 2 eyes

        for (auto& eyeData : eyes)
        {
            eyeData.pupilOffset = ImVec2(0, 0);
            eyeData.targetPupilOffset = ImVec2(0, 0);
            eyeData.blinkTimer = 0.0f;
            eyeData.isBlinking = false;
        }
    }

    void EyesView::calculateDynamicSizing(ImVec2 const& availableSize)
    {
        // Calculate eye radius based on available space
        float const toolbarHeight = 30.0f;  // Fixed toolbar height
        float const availableForEyes = availableSize.y - toolbarHeight - (EyePadding * 2.0f);

        // Calculate effective dimensions for the eyes
        float const effectiveHeight = availableForEyes;
        float const effectiveWidth = availableSize.x - (EyePadding * 2.0f);

        // Use the smaller dimension to determine radius, ensuring both eyes fit
        float const maxRadius = std::min(effectiveWidth * 0.3f, effectiveHeight * 0.4f);
        currentEyeRadius = std::max(MinEyeRadius, std::min(MaxEyeRadius, maxRadius));
    }

    ImVec2 EyesView::getConstrainedWindowSize(ImVec2 const& availableSize) const
    {
        if (useFixedSize)
        {
            return ImVec2(DefaultFixedWidth, DefaultFixedHeight);
        }

        // In custom size mode, use the full available space without artificial constraints
        float windowWidth = availableSize.x;
        float windowHeight = availableSize.y;

        // Only ensure minimum size to prevent unusably small windows
        float const minSize = MinEyeRadius * 2.0f + EyePadding * 4.0f;

        return ImVec2(
            std::max(minSize, windowWidth),
            std::max(minSize, windowHeight));
    }

    float EyesView::getTime() const
    {
        return std::chrono::duration<float>(std::chrono::steady_clock::now().time_since_epoch()).count();
    }
}
