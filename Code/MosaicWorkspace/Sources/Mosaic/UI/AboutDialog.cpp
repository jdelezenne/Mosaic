#include "Mosaic/UI/AboutDialog.hpp"

#include "Mosaic/UI/Utilities.hpp"

namespace Mosaic::UI
{
    void AboutDialog::render(bool& showDialog, BuildInfoData const& buildInfo, ExternalLibrariesData const& externalLibraries, ImageCache* imageCache)
    {
        float constexpr Padding = 20.0f;
        float constexpr DialogWidth = 600.0f;

        // Center the dialog in the main window
        ImGuiViewport const* viewport = ImGui::GetMainViewport();
        ImVec2 center = ImVec2(viewport->Pos.x + viewport->Size.x * 0.5f, viewport->Pos.y + viewport->Size.y * 0.5f);
        ImGui::setNextWindowPos(center, ImGui::Cond::Always, ImVec2(0.5f, 0.5f));
        ImGui::setNextWindowSize(ImVec2(DialogWidth, 0), ImGui::Cond::Always);

        ImGui::pushStyleVar(ImGui::StyleVar::WindowPadding, ImVec2(30, 30));

        ImGui::WindowFlags const flags = ImGui::WindowFlags::NoCollapse |
                                         ImGui::WindowFlags::NoResize |
                                         ImGui::WindowFlags::NoDocking |
                                         ImGui::WindowFlags::NoScrollbar |
                                         ImGui::WindowFlags::NoScrollWithMouse |
                                         ImGui::WindowFlags::NoTitleBar |
                                         ImGui::WindowFlags::Modal;
        bool wasShowing = showDialog;
        if (ImGui::beginPopupModal("About Mosaic##About", &showDialog, flags))
        {
            // Handle keyboard shortcuts to close dialog
            if (ImGui::IsKeyPressed(ImGuiKey_Escape) || ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter))
            {
                showDialog = false;
            }

            float const dialogWidth = ImGui::GetWindowSize().x;

            float const headerHeight = 150.0f;
            if (ImGui::beginChild("AppHeaderRegion", ImVec2(0, headerHeight), ImGui::ChildFlags::None, ImGui::WindowFlags::NoScrollbar | ImGui::WindowFlags::NoScrollWithMouse))
            {
                float const iconSize = 96.0f;
                float iconWidth = iconSize;
                float iconHeight = iconSize;
                bool hasIcon = false;

                if (imageCache != nullptr)
                {
                    CachedImage const* appIcon = imageCache->getImage("Images/App.png");

                    if (appIcon != nullptr && appIcon->isLoaded)
                    {
                        hasIcon = true;

                        float const aspect = static_cast<float>(appIcon->width) / static_cast<float>(appIcon->height);
                        if (aspect >= 1.0f)
                        {
                            iconHeight = iconWidth / aspect;
                        }
                        else
                        {
                            iconWidth = iconHeight * aspect;
                        }
                    }
                }

                float const nameHeight = ImGui::measureText("Mosaic").y * 2.5f;
                float const lineHeight = ImGui::GetTextLineHeight();
                float const spacing = ImGui::getStyle().ItemSpacing.y;
                float const contentHeight = nameHeight + spacing * 3 + lineHeight * 4;  // App name + 3 spacings + 4 text lines

                float const contentStartY = (headerHeight - contentHeight) * 0.5f;

                if (hasIcon)
                {
                    CachedImage const* appIcon = imageCache->getImage("Images/App.png");
                    float const iconPosY = (headerHeight - iconHeight) * 0.5f;
                    ImGui::SetCursorPos(ImVec2(30.0f, iconPosY));
                    ImGui::Image(reinterpret_cast<void*>(static_cast<intptr_t>(appIcon->textureId)), ImVec2(iconWidth, iconHeight));

                    ImGui::SetCursorPos(ImVec2(30.0f + iconWidth + 30.0f, contentStartY));
                }
                else
                {
                    ImGui::SetCursorPos(ImVec2(30.0f, contentStartY));
                }

                ImGui::beginGroup();

                // App name
                UI::textScaled("Mosaic", UI::Scale::ExtraHuge);

                ImGui::spacing();

                // Version and description
                String versionText = "Version " + buildInfo.version;
                if (!buildInfo.gitHash.isEmpty())
                {
                    versionText += " (" + buildInfo.gitHash + ")";
                }
                ImGui::text(versionText);

                ImGui::spacing();

                // Copyright
                String copyrightText = "Copyright © " + buildInfo.buildYear;
                ImGui::text(copyrightText);
                ImGui::text("Julien Delezenne");

                ImGui::endGroup();
            }
            ImGui::endChild();

            // Only show external libraries section if there are any libraries
            if (externalLibraries.count > 0)
            {
                ImGui::dummy(ImVec2(0, Padding));
                ImGui::separator();
                ImGui::dummy(ImVec2(0, 10.0f));

                ImGui::text("Built with these open-source libraries:");

                float const tableHeight = 250.0f;
                if (ImGui::beginChild("LibrariesScrollRegion", ImVec2(0, tableHeight), ImGui::ChildFlags::None, ImGui::WindowFlags::AlwaysVerticalScrollbar))
                {
                    if (ImGui::beginTable("ThirdPartyTable", 2, ImGui::TableFlags::RowBg | ImGui::TableFlags::Borders))
                    {
                        ImGui::tableSetupColumn("Library", ImGui::TableColumnFlags::WidthFixed, 150.0f);
                        ImGui::tableSetupColumn("Description", ImGui::TableColumnFlags::WidthStretch);
                        ImGui::tableHeadersRow();

                        auto addLibraryRow = [](String const& name, String const& description)
                        {
                            ImGui::tableNextRow();
                            ImGui::tableSetColumnIndex(0);
                            ImGui::text(name);
                            ImGui::tableSetColumnIndex(1);
                            ImGui::text(description);
                        };

                        // Display automatically generated external libraries
                        for (size_t i = 0; i < externalLibraries.count; ++i)
                        {
                            auto const& library = externalLibraries.libraries[i];
                            addLibraryRow(library.name, library.description);
                        }

                        ImGui::endTable();
                    }
                }
                ImGui::endChild();
            }

            ImGui::dummy(ImVec2(0, Padding));

            float constexpr ButtonWidth = 100.0f;
            ImGui::SetCursorPosX((dialogWidth - ButtonWidth) * 0.5f);
            if (ImGui::button("Close", ImVec2(ButtonWidth, 0)))
            {
                showDialog = false;
            }
            ImGui::endPopup();
        }
        else if (wasShowing && !showDialog)
        {
            showDialog = false;
        }

        ImGui::popStyleVar();
    }
}
