#include "Mosaic/UI/SplashWindow.hpp"

#include "Mosaic/UI/Common.hpp"
#include "Mosaic/UI/ImageCache.hpp"
#include "Mosaic/UI/Utilities.hpp"

namespace Mosaic::BuildInfo
{
    constexpr char const* Version = "0.1.0-unknown";
    constexpr char const* BuildTimestamp = "2025-08-29 22:50:19 UTC";
    constexpr char const* BuildYear = "2025";
    constexpr char const* GitHash = "cfbadf9";
    constexpr char const* GitBranch = "master";
    constexpr char const* GitTag = "";

    inline String getVersionString()
    {
        String version = Version;
        if (GitHash[0] != '\0')
        {
            version += " (";
            version += GitHash;
            version += ")";
        }
        return version;
    }

    inline String getCopyrightString()
    {
        return "Copyright © " + String(BuildYear);
    }
}

namespace Mosaic
{
    SplashWindow::SplashWindow()
        : currentStatus("Initializing...")
    {
    }

    SplashWindow::~SplashWindow()
    {
    }

    void SplashWindow::setProgress(float newProgress, String const& status)
    {
        progress = newProgress;
        currentStatus = status;
    }

    void SplashWindow::startFadeOut()
    {
        if (!fadeOut)
        {
            fadeOut = true;
            fadeStartTime = glfwGetTime();
        }
    }

    bool SplashWindow::isVisible() const
    {
        return !fadeOut || fadeAlpha > 0.0f;
    }

    bool SplashWindow::render(ImageCache* imageCache)
    {
        if (!isVisible())
        {
            return false;
        }

        // Update fade animation
        if (fadeOut)
        {
            double currentTime = glfwGetTime();
            double elapsed = currentTime - fadeStartTime;

            if (elapsed >= FadeDuration)
            {
                fadeAlpha = 0.0f;
                return false;
            }
            else
            {
                fadeAlpha = 1.0f - static_cast<float>(elapsed / FadeDuration);
            }
        }

        float constexpr SplashWidth = 500.0f;
        float constexpr SplashHeight = 300.0f;

        // Center the splash window in the main window
        ImGuiViewport const* viewport = ImGui::GetMainViewport();
        ImVec2 center = ImVec2(viewport->Pos.x + viewport->Size.x * 0.5f, viewport->Pos.y + viewport->Size.y * 0.5f);
        ImGui::setNextWindowPos(center, ImGui::Cond::Always, ImVec2(0.5f, 0.5f));
        ImGui::setNextWindowSize(ImVec2(SplashWidth, SplashHeight), ImGui::Cond::Always);

        // Apply fade alpha to all colors
        ImGui::pushStyleVar(ImGui::StyleVar::WindowPadding, ImVec2(40, 40));
        ImGui::pushStyleVar(ImGui::StyleVar::WindowRounding, 12.0f);
        ImGui::pushStyleVar(ImGui::StyleVar::Alpha, fadeAlpha);

        // Make window background transparent so our custom background shows
        ImGui::pushStyleColor(ImGui::Color::WindowBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
        ImGui::pushStyleColor(ImGui::Color::Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));

        ImGui::WindowFlags const flags = ImGui::WindowFlags::NoTitleBar |
                                         ImGui::WindowFlags::NoResize |
                                         ImGui::WindowFlags::NoMove |
                                         ImGui::WindowFlags::NoCollapse |
                                         ImGui::WindowFlags::NoScrollbar |
                                         ImGui::WindowFlags::NoScrollWithMouse |
                                         ImGui::WindowFlags::NoDocking |
                                         ImGui::WindowFlags::NoFocusOnAppearing |
                                         ImGui::WindowFlags::NoBringToFrontOnFocus;

        bool open = true;
        if (ImGui::begin("##SplashWindow", &open, flags))
        {
            float const contentWidth = ImGui::getContentSize().x;

            // Draw background image first (full window size)
            if (imageCache != nullptr)
            {
                CachedImage const* splashBg = imageCache->getImage("Images/Splash.png");
                if (splashBg != nullptr && splashBg->isLoaded)
                {
                    // Save current cursor position
                    ImVec2 originalCursor = ImGui::GetCursorPos();

                    // Reset cursor to top-left of content area
                    ImGui::SetCursorPos(ImVec2(0, 0));

                    // Draw background image to fill the entire window
                    ImVec2 windowSize = ImGui::GetWindowSize();
                    ImGui::Image(
                        reinterpret_cast<void*>(static_cast<intptr_t>(splashBg->textureId)),
                        windowSize);

                    // Restore cursor position for other content
                    ImGui::SetCursorPos(originalCursor);
                }
            }

            // App icon at the top, centered
            float const iconSize = 96.0f;
            bool hasIcon = false;

            if (imageCache != nullptr)
            {
                CachedImage const* appIcon = imageCache->getImage("Images/App.png");
                if (appIcon != nullptr && appIcon->isLoaded)
                {
                    hasIcon = true;

                    // Center the icon horizontally
                    float const iconX = (contentWidth - iconSize) * 0.5f;
                    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + iconX);

                    float const aspect = static_cast<float>(appIcon->width) / static_cast<float>(appIcon->height);
                    float iconWidth = iconSize;
                    float iconHeight = iconSize;

                    if (aspect >= 1.0f)
                    {
                        iconHeight = iconWidth / aspect;
                    }
                    else
                    {
                        iconWidth = iconHeight * aspect;
                    }

                    ImGui::Image(reinterpret_cast<void*>(static_cast<intptr_t>(appIcon->textureId)), ImVec2(iconWidth, iconHeight));
                }
            }

            if (!hasIcon)
            {
                // Placeholder if no icon
                ImGui::dummy(ImVec2(contentWidth, iconSize));
            }

            ImGui::spacing();
            ImGui::spacing();

            // App name with shadow for better visibility
            const char* appName = "Mosaic";
            UI::withFontScale(UI::Scale::Huge, [appName, contentWidth]()
                              {
                                  float const appNameWidth = ImGui::measureText(appName).x;
                                  float const appNameX = (contentWidth - appNameWidth) * 0.5f;

                                  // Draw shadow
                                  ImGui::SetCursorPosX(ImGui::GetCursorPosX() + appNameX + 2);
                                  ImGui::pushStyleColor(ImGui::Color::Text, ImVec4(0.0f, 0.0f, 0.0f, 0.8f));
                                  ImGui::text(appName);
                                  ImGui::popStyleColor();

                                  // Draw main text
                                  ImGui::SetCursorPosX(ImGui::GetCursorPosX() + appNameX - 2);
                                  ImGui::SetCursorPosY(ImGui::GetCursorPosY() - ImGui::GetTextLineHeight() - 2);
                                  ImGui::text(appName);
                              });

            ImGui::spacing();

            // Version
            String versionText = "Version " + BuildInfo::getVersionString();
            float const versionWidth = ImGui::measureText(versionText).x;
            float const versionX = (contentWidth - versionWidth) * 0.5f;
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + versionX);
            ImGui::textColored(ImVec4(0.7f, 0.7f, 0.7f, 1.0f), versionText);

            ImGui::spacing();
            ImGui::spacing();
            ImGui::spacing();

            // Status text with shadow for better visibility
            float const statusWidth = ImGui::measureText(currentStatus).x;
            float const statusX = (contentWidth - statusWidth) * 0.5f;

            // Draw shadow
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + statusX + 1);
            ImGui::pushStyleColor(ImGui::Color::Text, ImVec4(0.0f, 0.0f, 0.0f, 0.7f));
            ImGui::text(currentStatus);
            ImGui::popStyleColor();

            // Draw main text
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + statusX - 1);
            ImGui::SetCursorPosY(ImGui::GetCursorPosY() - ImGui::GetTextLineHeight() - 1);
            ImGui::text(currentStatus);

            ImGui::spacing();

            // Progress bar with enhanced visibility
            float constexpr ProgressBarHeight = 6.0f;
            ImGui::pushStyleVar(ImGui::StyleVar::FrameRounding, ProgressBarHeight * 0.5f);
            ImGui::pushStyleColor(ImGui::Color::FrameBg, ImVec4(0.1f, 0.1f, 0.1f, 0.8f));       // Darker background
            ImGui::pushStyleColor(ImGui::Color::PlotHistogram, ImVec4(0.2f, 0.7f, 1.0f, 1.0f)); // Brighter blue

            ImGui::ProgressBar(progress, ImVec2(contentWidth, ProgressBarHeight), "");

            ImGui::popStyleColor(2);
            ImGui::popStyleVar();
        }
        ImGui::end();

        ImGui::popStyleColor(2);
        ImGui::popStyleVar(3);

        return true;
    }
}
