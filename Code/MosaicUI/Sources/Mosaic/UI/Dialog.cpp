#include "Mosaic/UI/Dialog.hpp"
#include "Mosaic/UI/Utilities.hpp"

namespace Mosaic::UI
{
    String Dialog::getPopupTitleId() const
    {
        String const visible = title.isEmpty() ? String("Dialog") : title;
        String const unique = id.isEmpty() ? String("GenericDialog") : id;
        return visible + String("##") + unique;
    }

    bool Dialog::render(bool& show)
    {
        bool accepted = false;

        if (centerOnViewport)
        {
            ImGuiViewport const* viewport = ImGui::GetMainViewport();
            ImVec2 const center(viewport->Pos.x + viewport->Size.x * 0.5f,
                                viewport->Pos.y + viewport->Size.y * 0.5f);
            ImGui::setNextWindowPos(center, ImGui::Cond::Always, ImVec2(0.5f, 0.5f));
        }
        ImGui::setNextWindowSize(ImVec2(width, 0), ImGui::Cond::Always);

        ImGui::WindowFlags const flags = ImGui::WindowFlags::NoCollapse |
                                         ImGui::WindowFlags::NoResize |
                                         ImGui::WindowFlags::NoDocking |
                                         ImGui::WindowFlags::NoScrollbar |
                                         ImGui::WindowFlags::NoScrollWithMouse |
                                         ImGui::WindowFlags::NoTitleBar |
                                         ImGui::WindowFlags::Modal;

        bool const wasShowing = show;

        withDialogStyle([&]()
                        {
                            if (ImGui::beginPopupModal(getPopupTitleId(), &show, flags))
                            {
                                // Keyboard shortcuts to close/accept
                                bool const pressedEnter = ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter);
                                if (ImGui::IsKeyPressed(ImGuiKey_Escape))
                                {
                                    show = false;
                                }

                                float const contentWidth = ImGui::getContentSize().x;

                                // Optional icon centered
                                if (iconTexture != 0)
                                {
                                    float const x = (contentWidth - iconSize.x) * 0.5f;
                                    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + x);
                                    ImGui::Image(iconTexture, iconSize);
                                    ImGui::spacing();
                                }

                                // Title (left-aligned for standard dialog look)
                                if (!title.isEmpty())
                                {
                                    UI::textBoldScaled(title, UI::Scale::Larger);
                                    ImGui::spacing();
                                }

                                // Message centered like confirmation dialogs
                                if (!message.isEmpty())
                                {
                                    UI::centerText(message);
                                    ImGui::spacing();
                                }

                                // Custom content block
                                if (renderContent)
                                {
                                    renderContent();
                                }

                                // Buttons
                                if (!buttons.isEmpty())
                                {
                                    ImGui::spacing();
                                    UI::separator();
                                    ImGui::spacing();

                                    float constexpr DefaultButtonHeight = 28.0f;
                                    float constexpr ButtonSpacing = 12.0f;

                                    // Compute total width
                                    float totalWidth = 0.0f;
                                    for (auto const& b : buttons)
                                    {
                                        float const w = (b.width > 0.0f) ? b.width : ImGui::measureText(b.label).x + 20.0f;
                                        totalWidth += w;
                                    }
                                    totalWidth += ButtonSpacing * static_cast<float>(buttons.getCount() - 1);

                                    float const startX = (contentWidth - totalWidth) * 0.5f;
                                    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + startX);

                                    // Track first primary button for Enter key
                                    int primaryIndex = -1;
                                    for (int i = 0; i < static_cast<int>(buttons.getCount()); ++i)
                                    {
                                        if (buttons[i].primary)
                                        {
                                            primaryIndex = i;
                                            break;
                                        }
                                    }

                                    for (int i = 0; i < static_cast<int>(buttons.getCount()); ++i)
                                    {
                                        DialogButton const& b = buttons[i];
                                        float const w = (b.width > 0.0f) ? b.width : ImGui::measureText(b.label).x + 20.0f;

                                        if (b.primary)
                                        {
                                            ImGui::pushStyleColor(ImGui::Color::Button, ImVec4(0.0f, 0.5f, 1.0f, 1.0f));
                                            ImGui::pushStyleColor(ImGui::Color::ButtonHovered, ImVec4(0.2f, 0.6f, 1.0f, 1.0f));
                                            ImGui::pushStyleColor(ImGui::Color::ButtonActive, ImVec4(0.0f, 0.45f, 0.95f, 1.0f));
                                            ImGui::pushStyleColor(ImGui::Color::Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
                                        }
                                        else
                                        {
                                            ImGui::pushStyleColor(ImGui::Color::Button, ImVec4(0.35f, 0.35f, 0.35f, 1.0f));
                                            ImGui::pushStyleColor(ImGui::Color::ButtonHovered, ImVec4(0.4f, 0.4f, 0.4f, 1.0f));
                                            ImGui::pushStyleColor(ImGui::Color::ButtonActive, ImVec4(0.3f, 0.3f, 0.3f, 1.0f));
                                            ImGui::pushStyleColor(ImGui::Color::Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
                                        }

                                        bool clicked = ImGui::button(b.label, ImVec2(w, DefaultButtonHeight));
                                        ImGui::popStyleColor(4);

                                        if (!clicked && pressedEnter && i == primaryIndex)
                                        {
                                            clicked = true;
                                        }

                                        if (clicked)
                                        {
                                            bool close = true;
                                            if (b.onClick)
                                            {
                                                close = b.onClick();
                                                if (b.primary && close)
                                                {
                                                    accepted = true;
                                                }
                                            }
                                            if (close)
                                            {
                                                show = false;
                                            }
                                        }

                                        if (i + 1 < static_cast<int>(buttons.getCount()))
                                        {
                                            ImGui::sameLine(0.0f, ButtonSpacing);
                                        }
                                    }
                                }

                                ImGui::endPopup();
                            }
                        });

        if (wasShowing && !show)
        {
            // ensure consistent state when closed externally
        }

        return accepted;
    }
}
