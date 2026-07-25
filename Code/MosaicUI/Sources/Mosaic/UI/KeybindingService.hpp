#pragma once

#include "Mosaic/Commands/CommandService.hpp"
#include "Mosaic/Core/Function.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Core/TypeInfo/TypeInfo.hpp"  // IWYU pragma: keep
#include "Mosaic/Core/Foundation.hpp"

namespace Mosaic
{
    class SettingsService;
}

namespace Mosaic::UI
{
    class IWindowService;

    /// @brief Command info for compatibility
    struct CommandInfo
    {
        String id;
        String title;
        String icon;
        String paletteTitle;

        MOSAIC_TYPE_INFO(CommandInfo)
        MOSAIC_FIELD(id)
        MOSAIC_FIELD(title)
        MOSAIC_FIELD(icon)
        MOSAIC_FIELD(paletteTitle)
    };

    enum class KeyCode : int
    {
        None = 0,
        // Letters
        A,
        B,
        C,
        D,
        E,
        F,
        G,
        H,
        I,
        J,
        K,
        L,
        M,
        N,
        O,
        P,
        Q,
        R,
        S,
        T,
        U,
        V,
        W,
        X,
        Y,
        Z,
        // Punctuation
        Comma,
        // Special keys
        Tab,
        // Arrow keys
        Left,
        Right,
        Up,
        Down,
        // Control keys
        Escape,
        // Function keys
        F1,
        F2,
        F3,
        F4,
        F5,
        F6,
        F7,
        F8,
        F9,
        F10,
        F11,
        F12,
        F13,
        F14,
        F15,
        F16,
        F17,
        F18,
        F19,
        F20,
        F21,
        F22,
        F23,
        F24,
    };

    struct KeyBinding final
    {
        KeyCode key = KeyCode::None;
        int mods = 0;  // Mod::* bitmask

        bool isValid() const
        {
            return key != KeyCode::None;
        }

        MOSAIC_TYPE_INFO(KeyBinding)
        MOSAIC_FIELD(key)
        MOSAIC_FIELD(mods)
    };

    /// @brief Service for managing keyboard shortcuts and key bindings
    class KeybindingService final
    {
    private:
        struct KeyBindingData final
        {
            String commandId;
            KeyBinding defaultBinding;
            KeyBinding currentBinding;
            String source;
        };

        HashMap<String, KeyBindingData> commandBindings;

        // Reverse lookup: (key,mods) -> commandId
        HashMap<int64, String> keyComboToCommand;

        CommandService* commandService = nullptr;

        // Capture state
        bool captureActive = false;
        Function<void(KeyBinding)> captureCallback;

    public:
        KeybindingService(CommandService* service);

        /// @brief Register a key binding for a command
        void registerKeybinding(String const& commandId, KeyBinding const& defaultBinding);

        /// @brief Register a key binding for a command with source information
        void registerKeybinding(String const& commandId, KeyBinding const& defaultBinding, String const& source);

        /// @brief Trigger command by key combination
        bool triggerByKey(KeyCode key, int mods);

        /// @brief Get current key binding for a command
        KeyBinding getBinding(String const& commandId) const;

        /// @brief Get default key binding for a command
        KeyBinding getDefaultBinding(String const& commandId) const;

        /// @brief Get key binding as display string
        String getBindingLabel(String const& commandId) const;

        /// @brief Get default key binding as display string
        String getDefaultBindingLabel(String const& commandId) const;

        /// @brief Set custom key binding for a command
        bool setBinding(String const& commandId, KeyBinding const& binding);

        /// @brief Set key binding from string representation
        bool setBindingFromString(String const& commandId, String const& bindingString);

        /// @brief Remove key binding for a command
        void removeBinding(String const& commandId);

        /// @brief Check if a key combination is already bound
        bool isKeyComboUsed(KeyCode key, int mods) const;

        /// @brief Get command ID bound to a key combination
        String getBoundCommand(KeyCode key, int mods) const;

        /// @brief Get all registered key bindings
        Vector<String> getBoundCommands() const;

        /// @brief Get the source of a keybinding
        String getBindingSource(String const& commandId) const;

        /// @brief Reset a command's binding to default
        void resetToDefault(String const& commandId);

        /// @brief Reset all bindings to defaults
        void resetAllToDefaults();

        /// @brief Load key bindings from settings
        void load(SettingsService* settings);

        /// @brief Save key bindings to settings
        void save(SettingsService* settings) const;

        // Utility functions
        static String bindingToString(KeyBinding const& binding);
        static KeyBinding stringToBinding(String const& text);

        // Capture API for rebinding keys
        void beginCapture(Function<void(KeyBinding)> onCaptured);
        void cancelCapture();
        bool isCapturing() const;
        bool handleKeyEvent(KeyCode key, int mods);

        /// @brief Check if a command has a keybinding registered
        bool hasBinding(String const& commandId) const;

        /// @brief Get menu label for command (for MainWindow compatibility)
        String getMenuLabel(String const& commandId) const;

        /// @brief Get all commands with bindings (for CommandPalette compatibility)
        Vector<CommandInfo> getCommands() const;

        /// @brief Execute command (for CommandPalette compatibility)
        bool execute(String const& commandId);

        /// @brief Execute command with UI prompt for arguments if needed
        void executeWithInput(String const& commandId);

    private:
        /// @brief Rebuild reverse lookup map
        void rebuildKeyComboMap();

        /// @brief Convert key and modifiers to lookup key
        int64 makeKeyComboKey(KeyCode key, int mods) const;

        /// @brief Check if key code represents a modifier key
        static bool isModifierKey(KeyCode key);

        /// @brief Get display name for key code
        static String keyNameFromKeyCode(KeyCode key);
    };
}
