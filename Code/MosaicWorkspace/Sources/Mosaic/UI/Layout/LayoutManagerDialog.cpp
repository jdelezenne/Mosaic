#include "Mosaic/UI/Layout/LayoutManagerDialog.hpp"

#include "Mosaic/Core/Logging.hpp"

namespace Mosaic::UI
{
    void LayoutManagerDialog::initialize(LayoutManagerService* layoutMgr, IWindowService* windowSvc)
    {
        layoutManagerService = layoutMgr;
        windowService = windowSvc;
    }

    void LayoutManagerDialog::show()
    {
        if (!layoutManagerService || !windowService)
        {
            MOSAIC_LOG_ERROR("LayoutManagerDialog", "Services not properly initialized");
            return;
        }

        // Reset dialog state for fresh display
        isOpen = true;
        pendingRefresh = true;
        selectedLayoutIndex = -1;
        selectedLayoutName.removeAll();

        // Create custom dialog using WindowService
        CustomDialogOptions options = {
            .title = "Manage Layouts",
            .modal = false,
            .minWidth = 420.0f,
            .minHeight = 400.0f,
            .maxWidthFraction = 0.50f,
            .maxHeightFraction = 0.80f,
            .autoResize = false,
        };

        // Create Close button for the dialog
        Vector<CustomDialogButton> buttons;
        buttons.append({.text = "Close",
                        .isPrimary = true,
                        .isCloseAffordance = true,
                        .action = [this]() -> Optional<String>
                        {
                            isOpen = false;
                            return std::nullopt;
                        }});

        auto thenable = windowService->showCustomDialog(
            options,
            [this](ImVec2 contentSize) -> bool
            {
                return renderContent(contentSize);
            },
            buttons);

        if (thenable)
        {
            thenable->onResolve([this](String const&)
                                {
                                    isOpen = false;
                                });
        }
    }

    void LayoutManagerDialog::refreshLayoutList()
    {
        if (!layoutManagerService)
        {
            return;
        }

        layoutNames = layoutManagerService->getLayoutNames();

        // Reset selection if it's out of bounds
        if (selectedLayoutIndex >= static_cast<int>(layoutNames.getCount()))
        {
            selectedLayoutIndex = -1;
            selectedLayoutName.removeAll();
        }

        updateSelectedLayoutName();
        pendingRefresh = false;
    }

    bool LayoutManagerDialog::renderContent(ImVec2 contentSize)
    {
        if (pendingRefresh)
        {
            refreshLayoutList();
        }

        // Handle pending actions
        if (pendingNewLayout)
        {
            handleNewLayout();
            pendingNewLayout = false;
        }

        if (pendingRename)
        {
            handleRename();
            pendingRename = false;
        }

        if (pendingDelete)
        {
            handleDelete();
            pendingDelete = false;
        }

        // Header
        ImGui::text("Select a layout to manage:");

        // Calculate sizes for layout
        const float buttonWidth = 100.0f;
        const float spacing = ImGui::getStyle().ItemSpacing.x;
        const float headerHeight = ImGui::GetTextLineHeight() + ImGui::getStyle().ItemSpacing.y * 2;

        // List takes up left side, buttons on right, minus header space
        ImVec2 listSize = ImVec2(contentSize.x - buttonWidth - spacing * 2, contentSize.y - headerHeight);

        // Layout list on the left
        if (ImGui::beginChild("LayoutList", listSize, ImGui::ChildFlags::Borders))
        {
            if (layoutNames.isEmpty())
            {
                ImGui::textDisabled("No saved layouts");
            }
            else
            {
                String activeLayoutName = layoutManagerService->getCurrentActiveLayoutName();

                for (int i = 0; i < static_cast<int>(layoutNames.getCount()); ++i)
                {
                    bool isSelected = (i == selectedLayoutIndex);
                    bool isActive = (layoutNames[i] == activeLayoutName);

                    // Special styling for active layout
                    if (isActive)
                    {
                        ImGui::pushStyleColor(ImGui::Color::Text, ImVec4(0.2f, 0.8f, 0.2f, 1.0f)); // Green text for active
                    }

                    String displayName = layoutNames[i];

                    if (isActive)
                    {
                        displayName += " (Active)";
                    }

                    if (ImGui::selectable(displayName, isSelected, ImGui::SelectableFlags::AllowDoubleClick))
                    {
                        selectedLayoutIndex = i;
                        updateSelectedLayoutName();

                        // Double-click to apply layout
                        if (ImGui::isMouseDoubleClicked(ImGui::MouseButton::Left))
                        {
                            applyLayout();
                        }
                    }

                    if (isActive)
                    {
                        ImGui::popStyleColor(); // Restore normal text color
                    }
                }
            }
        }
        ImGui::endChild();

        // Buttons vertically arranged on the right side
        ImGui::sameLine();

        ImGui::beginGroup();
        {
            bool hasSelection = this->hasSelection();
            String activeLayoutName = layoutManagerService->getCurrentActiveLayoutName();
            bool isSelectedActive = hasSelection && (selectedLayoutName == activeLayoutName);

            // Make Active button - enabled when selection is not the current active layout
            ImGui::beginDisabled(!hasSelection || isSelectedActive);
            if (ImGui::button("Make Active", ImVec2(buttonWidth, 0)))
            {
                if (hasSelection && !isSelectedActive)
                {
                    makeActiveLayout();
                }
            }
            ImGui::endDisabled();

            if (ImGui::button("New...", ImVec2(buttonWidth, 0)))
            {
                pendingNewLayout = true;
            }

            ImGui::beginDisabled(!hasSelection);
            if (ImGui::button("Rename...", ImVec2(buttonWidth, 0)))
            {
                if (hasSelection)
                {
                    pendingRename = true;
                }
            }
            ImGui::endDisabled();

            ImGui::beginDisabled(!hasSelection);
            if (ImGui::button("Save", ImVec2(buttonWidth, 0)))
            {
                if (hasSelection)
                {
                    saveCurrentLayoutToSelected();
                }
            }
            ImGui::endDisabled();

            ImGui::beginDisabled(!hasSelection);
            if (ImGui::button("Delete", ImVec2(buttonWidth, 0)))
            {
                if (hasSelection)
                {
                    pendingDelete = true;
                }
            }
            ImGui::endDisabled();
        }
        ImGui::endGroup();

        return !isOpen; // Close dialog if isOpen flag is false
    }

    void LayoutManagerDialog::handleNewLayout()
    {
        if (!windowService || !layoutManagerService)
        {
            return;
        }

        InputBoxOptions options = {
            .title = "New Layout",
            .prompt = "Enter a name for the new layout:",
            .placeHolder = "Layout name",
            .modal = true,
        };

        // Add validation callback
        options.validation = [this](String const& input) -> InputValidationResult
        {
            // Check for empty or whitespace-only input
            StringUtilities::trim(input);

            if (input.isEmpty())
            {
                return {false, "Layout name cannot be empty."};
            }

            // Check for existing layout
            if (layoutManagerService && layoutManagerService->hasLayout(input))
            {
                return {false, "A layout with this name already exists."};
            }

            return {true, ""};
        };

        auto thenable = windowService->showInputBox(options);
        thenable->onResolve([this](String const& result)
                            {
                                if (!result.isEmpty())
                                {
                                    String trimmed = StringUtilities::trim(result);

                                    if (!trimmed.isEmpty())
                                    {
                                        if (layoutManagerService->saveLayout(trimmed))
                                        {
                                            layoutManagerService->setCurrentActiveLayout(trimmed); // Make new layout active
                                            pendingRefresh = true;
                                            MOSAIC_LOG_INFO("LayoutManagerDialog", "Created new layout '{}' and made it active", trimmed);
                                        }
                                        else
                                        {
                                            MOSAIC_LOG_ERROR("LayoutManagerDialog", "Failed to save layout '{}'", trimmed);
                                            windowService->showErrorMessage("Failed to save layout '" + trimmed + "'.", {"OK"});
                                        }
                                    }
                                }
                            });
    }

    void LayoutManagerDialog::handleRename()
    {
        if (!hasSelection() || !windowService || !layoutManagerService)
        {
            return;
        }

        InputBoxOptions options = {
            .title = "Rename Layout",
            .prompt = "Enter a new name for the layout:",
            .value = selectedLayoutName,
            .modal = true,
        };

        // Add validation callback
        options.validation = [this, oldName = selectedLayoutName](String const& input) -> InputValidationResult
        {
            // Check for empty or whitespace-only input
            StringUtilities::trim(input);

            if (input.isEmpty())
            {
                return {false, "Layout name cannot be empty."};
            }

            // No change is OK
            if (input == oldName)
            {
                return {true, ""};
            }

            // Check for existing layout
            if (layoutManagerService && layoutManagerService->hasLayout(input))
            {
                return {false, "A layout with this name already exists."};
            }

            return {true, ""};
        };

        auto thenable = windowService->showInputBox(options);
        thenable->onResolve([this, oldName = selectedLayoutName](String const& result)
                            {
                                if (!result.isEmpty())
                                {
                                    StringUtilities::trim(result);

                                    if (result == oldName)
                                    {
                                        // No change, just return
                                        return;
                                    }

                                    {
                                        if (layoutManagerService->renameLayout(oldName, result))
                                        {
                                            pendingRefresh = true;
                                            MOSAIC_LOG_INFO("LayoutManagerDialog", "Renamed layout '{}' to '{}'", oldName, result);
                                        }
                                        else
                                        {
                                            MOSAIC_LOG_ERROR("LayoutManagerDialog", "Failed to rename layout '{}'", oldName);
                                            windowService->showErrorMessage("Failed to rename layout '" + oldName + "'.", {"OK"});
                                        }
                                    }
                                }
                            });
    }

    void LayoutManagerDialog::handleDelete()
    {
        if (!hasSelection() || !windowService || !layoutManagerService)
        {
            return;
        }

        String message = "Are you sure you want to delete the layout '" + selectedLayoutName + "'?\n\nThis action cannot be undone.";
        Vector<String> items = {"Delete", "Cancel"};

        auto thenable = windowService->showWarningMessage(message, items);
        thenable->onResolve([this, layoutName = selectedLayoutName](String const& result)
                            {
                                if (result == "Delete")
                                {
                                    if (layoutManagerService->deleteLayout(layoutName))
                                    {
                                        pendingRefresh = true;
                                        selectedLayoutIndex = -1;
                                        selectedLayoutName.removeAll();
                                        MOSAIC_LOG_INFO("LayoutManagerDialog", "Deleted layout '{}'", layoutName);
                                    }
                                    else
                                    {
                                        MOSAIC_LOG_ERROR("LayoutManagerDialog", "Failed to delete layout '{}'", layoutName);
                                    }
                                }
                            });
    }

    void LayoutManagerDialog::applyLayout()
    {
        if (!hasSelection() || !layoutManagerService)
        {
            return;
        }

        if (layoutManagerService->loadLayout(selectedLayoutName))
        {
            MOSAIC_LOG_INFO("LayoutManagerDialog", "Applied layout '{}'", selectedLayoutName);
        }
        else
        {
            MOSAIC_LOG_ERROR("LayoutManagerDialog", "Failed to apply layout '{}'", selectedLayoutName);
        }
    }

    void LayoutManagerDialog::makeActiveLayout()
    {
        if (!hasSelection() || !layoutManagerService)
        {
            return;
        }

        layoutManagerService->setCurrentActiveLayout(selectedLayoutName);
        MOSAIC_LOG_INFO("LayoutManagerDialog", "Made layout '{}' active", selectedLayoutName);
    }

    void LayoutManagerDialog::saveCurrentLayoutToSelected()
    {
        if (!hasSelection() || !layoutManagerService || !windowService)
        {
            return;
        }

        // Ask for confirmation before overwriting
        String message = "Are you sure you want to save the current layout to '" + selectedLayoutName + "'?\n\nThis will overwrite the existing layout.";
        Vector<String> items = {"Save", "Cancel"};

        auto thenable = windowService->showWarningMessage(message, items);
        thenable->onResolve([this, layoutName = selectedLayoutName](String const& result)
                            {
                                if (result == "Save")
                                {
                                    if (layoutManagerService->saveLayout(layoutName))
                                    {
                                        MOSAIC_LOG_INFO("LayoutManagerDialog", "Saved current layout to '{}'", layoutName);
                                    }
                                    else
                                    {
                                        MOSAIC_LOG_ERROR("LayoutManagerDialog", "Failed to save current layout to '{}'", layoutName);
                                        windowService->showErrorMessage("Failed to save current layout to '" + layoutName + "'.", {"OK"});
                                    }
                                }
                            });
    }

    void LayoutManagerDialog::updateSelectedLayoutName()
    {
        if (hasSelection())
        {
            selectedLayoutName = layoutNames[selectedLayoutIndex];
        }
        else
        {
            selectedLayoutName.removeAll();
        }
    }
}
