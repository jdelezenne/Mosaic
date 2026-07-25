#include "Mosaic/UI/KeybindingService.hpp"

#include "Mosaic/Commands/CommandService.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Services/NotificationService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/UI/IWindowService.hpp"

#include <nlohmann/json.hpp>

namespace Mosaic::UI
{
    MOSAIC_ENUM_TYPE(KeyCode)
    MOSAIC_ENUM_VALUE(KeyCode, None)
    MOSAIC_ENUM_VALUE(KeyCode, A)
    MOSAIC_ENUM_VALUE(KeyCode, B)
    MOSAIC_ENUM_VALUE(KeyCode, C)
    MOSAIC_ENUM_VALUE(KeyCode, D)
    MOSAIC_ENUM_VALUE(KeyCode, E)
    MOSAIC_ENUM_VALUE(KeyCode, F)
    MOSAIC_ENUM_VALUE(KeyCode, G)
    MOSAIC_ENUM_VALUE(KeyCode, H)
    MOSAIC_ENUM_VALUE(KeyCode, I)
    MOSAIC_ENUM_VALUE(KeyCode, J)
    MOSAIC_ENUM_VALUE(KeyCode, K)
    MOSAIC_ENUM_VALUE(KeyCode, L)
    MOSAIC_ENUM_VALUE(KeyCode, M)
    MOSAIC_ENUM_VALUE(KeyCode, N)
    MOSAIC_ENUM_VALUE(KeyCode, O)
    MOSAIC_ENUM_VALUE(KeyCode, P)
    MOSAIC_ENUM_VALUE(KeyCode, Q)
    MOSAIC_ENUM_VALUE(KeyCode, R)
    MOSAIC_ENUM_VALUE(KeyCode, S)
    MOSAIC_ENUM_VALUE(KeyCode, T)
    MOSAIC_ENUM_VALUE(KeyCode, U)
    MOSAIC_ENUM_VALUE(KeyCode, V)
    MOSAIC_ENUM_VALUE(KeyCode, W)
    MOSAIC_ENUM_VALUE(KeyCode, X)
    MOSAIC_ENUM_VALUE(KeyCode, Y)
    MOSAIC_ENUM_VALUE(KeyCode, Z)
    MOSAIC_ENUM_VALUE(KeyCode, Comma)
    MOSAIC_ENUM_VALUE(KeyCode, Tab)
    MOSAIC_ENUM_VALUE(KeyCode, Left)
    MOSAIC_ENUM_VALUE(KeyCode, Right)
    MOSAIC_ENUM_VALUE(KeyCode, Up)
    MOSAIC_ENUM_VALUE(KeyCode, Down)
    MOSAIC_ENUM_VALUE(KeyCode, Escape)
    MOSAIC_ENUM_VALUE(KeyCode, F1)
    MOSAIC_ENUM_VALUE(KeyCode, F2)
    MOSAIC_ENUM_VALUE(KeyCode, F3)
    MOSAIC_ENUM_VALUE(KeyCode, F4)
    MOSAIC_ENUM_VALUE(KeyCode, F5)
    MOSAIC_ENUM_VALUE(KeyCode, F6)
    MOSAIC_ENUM_VALUE(KeyCode, F7)
    MOSAIC_ENUM_VALUE(KeyCode, F8)
    MOSAIC_ENUM_VALUE(KeyCode, F9)
    MOSAIC_ENUM_VALUE(KeyCode, F10)
    MOSAIC_ENUM_VALUE(KeyCode, F11)
    MOSAIC_ENUM_VALUE(KeyCode, F12)
    MOSAIC_ENUM_VALUE(KeyCode, F13)
    MOSAIC_ENUM_VALUE(KeyCode, F14)
    MOSAIC_ENUM_VALUE(KeyCode, F15)
    MOSAIC_ENUM_VALUE(KeyCode, F16)
    MOSAIC_ENUM_VALUE(KeyCode, F17)
    MOSAIC_ENUM_VALUE(KeyCode, F18)
    MOSAIC_ENUM_VALUE(KeyCode, F19)
    MOSAIC_ENUM_VALUE(KeyCode, F20)
    MOSAIC_ENUM_VALUE(KeyCode, F21)
    MOSAIC_ENUM_VALUE(KeyCode, F22)
    MOSAIC_ENUM_VALUE(KeyCode, F23)
    MOSAIC_ENUM_VALUE(KeyCode, F24)

    KeybindingService::KeybindingService(CommandService* service)
        : commandService(service)
    {
    }

    void KeybindingService::registerKeybinding(String const& commandId, KeyBinding const& defaultBinding)
    {
        registerKeybinding(commandId, defaultBinding, "Application");
    }

    void KeybindingService::registerKeybinding(String const& commandId, KeyBinding const& defaultBinding, String const& source)
    {
        auto iter = commandBindings.find(commandId);
        if (iter != commandBindings.end())
        {
            iter->second.defaultBinding = defaultBinding;
            iter->second.source = source;
        }
        else
        {
            KeyBindingData data{
                .commandId = commandId,
                .defaultBinding = defaultBinding,
                .currentBinding = defaultBinding,
                .source = source,
            };
            commandBindings[commandId] = data;
        }

        rebuildKeyComboMap();
    }

    bool KeybindingService::triggerByKey(KeyCode key, int mods)
    {
        int64 keyCombo = makeKeyComboKey(key, mods);
        auto iter = keyComboToCommand.find(keyCombo);
        if (iter == keyComboToCommand.end())
        {
            return false;
        }

        return commandService->executeCommand(iter->second);
    }

    KeyBinding KeybindingService::getBinding(String const& commandId) const
    {
        auto iter = commandBindings.find(commandId);
        if (iter == commandBindings.end())
        {
            return {};
        }

        return iter->second.currentBinding;
    }

    KeyBinding KeybindingService::getDefaultBinding(String const& commandId) const
    {
        auto iter = commandBindings.find(commandId);
        if (iter != commandBindings.end())
        {
            return {};
        }

        return iter->second.defaultBinding;
    }

    String KeybindingService::getBindingLabel(String const& commandId) const
    {
        KeyBinding binding = getBinding(commandId);
        return bindingToString(binding);
    }

    String KeybindingService::getDefaultBindingLabel(String const& commandId) const
    {
        KeyBinding binding = getDefaultBinding(commandId);
        return bindingToString(binding);
    }

    bool KeybindingService::setBinding(String const& commandId, KeyBinding const& binding)
    {
        // Check if this key combo is already used by another command
        if (binding.isValid())
        {
            int64 keyCombo = makeKeyComboKey(binding.key, binding.mods);
            auto existingIt = keyComboToCommand.find(keyCombo);
            if (existingIt != keyComboToCommand.end() && existingIt->second != commandId)
            {
                // Show notification about the keybinding conflict
                String const bindingStr = bindingToString(binding);
                String const existingCommandId = existingIt->second;
                String existingCommandTitle = existingCommandId;

                // Try to get a more user-friendly command title
                auto const existingCommand = commandService->getRegistry()->getCommand(existingCommandId);

                if (existingCommand != nullptr && !existingCommand->title.isEmpty())
                {
                    existingCommandTitle = existingCommand->title;
                }

                // Show warning notification
                auto notificationService = MOSAIC_SERVICE(NotificationService);
                if (notificationService != nullptr)
                {
                    String message = "The key combination '" + bindingStr +
                                     "' is already assigned to '" + existingCommandTitle + "'.";
                    notificationService->showTemporaryWarning(message, 5);
                }

                return false; // Key combo already in use
            }
        }

        auto iter = commandBindings.find(commandId);
        if (iter == commandBindings.end())
        {
            // Create a new entry
            KeyBindingData data{
                .commandId = commandId,
                .defaultBinding = {},
                .currentBinding = binding,
                .source = "User",
            };
            commandBindings[commandId] = data;

            MOSAIC_LOG_DEBUG("KeybindingService", "Created new keybinding entry for command: {}", commandId);
        }
        else
        {
            // Update an existing entry
            iter->second.currentBinding = binding;

            MOSAIC_LOG_DEBUG("KeybindingService", "Updated keybinding for command: {}", commandId);
        }

        rebuildKeyComboMap();
        return true;
    }

    bool KeybindingService::setBindingFromString(String const& commandId, String const& bindingString)
    {
        KeyBinding binding = stringToBinding(bindingString);
        return setBinding(commandId, binding);
    }

    void KeybindingService::removeBinding(String const& commandId)
    {
        commandBindings.remove(commandId);

        rebuildKeyComboMap();
    }

    bool KeybindingService::isKeyComboUsed(KeyCode key, int mods) const
    {
        int64 keyCombo = makeKeyComboKey(key, mods);
        return keyComboToCommand.find(keyCombo) != keyComboToCommand.end();
    }

    String KeybindingService::getBoundCommand(KeyCode key, int mods) const
    {
        int64 keyCombo = makeKeyComboKey(key, mods);
        auto iter = keyComboToCommand.find(keyCombo);
        return (iter != keyComboToCommand.end()) ? iter->second : "";
    }

    Vector<String> KeybindingService::getBoundCommands() const
    {
        Vector<String> result;
        result.reserve(commandBindings.getCount());

        for (auto const& [commandId, data] : commandBindings)
        {
            if (data.currentBinding.isValid())
            {
                result.append(commandId);
            }
        }

        std::sort(result.begin(), result.end());
        return result;
    }

    String KeybindingService::getBindingSource(String const& commandId) const
    {
        auto iter = commandBindings.find(commandId);
        if (iter != commandBindings.end())
        {
            return iter->second.source;
        }
        return "";
    }

    void KeybindingService::resetToDefault(String const& commandId)
    {
        auto iter = commandBindings.find(commandId);
        if (iter != commandBindings.end())
        {
            iter->second.currentBinding = iter->second.defaultBinding;
            rebuildKeyComboMap();
        }
    }

    void KeybindingService::resetAllToDefaults()
    {
        for (auto& [commandId, data] : commandBindings)
        {
            data.currentBinding = data.defaultBinding;
        }

        rebuildKeyComboMap();
    }

    void KeybindingService::load(SettingsService* settings)
    {
        String const keybindingsJson = settings->get<String>("keybindings");

        if (keybindingsJson == "null" || keybindingsJson.isEmpty())
        {
            MOSAIC_LOG_WARNING("KeybindingService", "Failed to parse keybindings");

            rebuildKeyComboMap();
            return;
        }

        // Load keybindings from single JSON setting
        auto json = nlohmann::json::parse(keybindingsJson);

        if (!json.is_object())
        {
            MOSAIC_LOG_WARNING("KeybindingService", "Failed to parse keybindings");

            rebuildKeyComboMap();
            return;
        }

        int loadedCount = 0;

        // First, update existing entries
        for (auto& [commandId, data] : commandBindings)
        {
            if (json.contains(std::string(commandId)) && json[std::string(commandId)].is_string())
            {
                String bindingString = json[std::string(commandId)].get<String>();

                if (!bindingString.isEmpty())
                {
                    data.currentBinding = stringToBinding(bindingString);
                    loadedCount++;
                }
            }
        }

        // Then, create entries for commands in JSON that don't exist yet
        for (auto const& [commandId, bindingValue] : json.items())
        {
            if (commandBindings.find(commandId) == commandBindings.end() && bindingValue.is_string())
            {
                String bindingString = bindingValue.get<String>();

                if (!bindingString.isEmpty())
                {
                    KeyBindingData data;
                    data.commandId = commandId;
                    data.defaultBinding = KeyBinding{}; // No default binding yet
                    data.currentBinding = stringToBinding(bindingString);
                    data.source = "User";
                    commandBindings[commandId] = data;
                    loadedCount++;

                    MOSAIC_LOG_DEBUG("KeybindingService", "Created keybinding entry from settings: {} -> {}", commandId, bindingString);
                }
            }
        }

        MOSAIC_LOG_INFO("KeybindingService", "Loaded {} keybindings", loadedCount);

        for (auto const& [id, data] : commandBindings)
        {
            MOSAIC_LOG_DEBUG("KeybindingService", "Loaded entry: ID = {}, current = {}, default = {}", id, bindingToString(data.currentBinding), bindingToString(data.defaultBinding));
        }

        rebuildKeyComboMap();
    }

    void KeybindingService::save(SettingsService* settings) const
    {
        if (!settings)
        {
            return;
        }

        try
        {
            // Save all keybindings as single JSON setting
            nlohmann::json json = nlohmann::json::object(); // Ensure we start with an object

            for (auto const& [commandId, data] : commandBindings)
            {
                if (data.currentBinding.isValid())
                {
                    // Only save bindings that differ from their defaults
                    bool isDifferentFromDefault = data.defaultBinding.key != data.currentBinding.key ||
                                                  data.defaultBinding.mods != data.currentBinding.mods;

                    if (isDifferentFromDefault)
                    {
                        String bindingStr = bindingToString(data.currentBinding);
                        if (!bindingStr.isEmpty())
                        {
                            json[std::string(commandId)] = std::string(bindingStr);
                        }
                    }
                }
            }

            String keybindingsJson = json.dump();

            MOSAIC_LOG_DEBUG("KeybindingService", "Saving keybindings JSON ({} bindings): {}", json.size(), keybindingsJson);

            settings->set<String>("keybindings", keybindingsJson);
        }
        catch (nlohmann::json::exception const& e)
        {
            MOSAIC_LOG_ERROR("KeybindingService", "Failed to serialize keybindings to JSON: {}", e.what());

            settings->reset("keybindings");
            return;
        }

        settings->save();
    }

    String KeybindingService::bindingToString(KeyBinding const& binding)
    {
        if (!binding.isValid())
        {
            return "";
        }

        String result;

        // Add modifiers using Unicode symbols
        if (binding.mods & Mod::Control)
        {
            result += "⌃";
        }

        if (binding.mods & Mod::Shift)
        {
            result += "⇧";
        }

        if (binding.mods & Mod::Alt)
        {
            result += "⌥";
        }

        if (binding.mods & Mod::Super)
        {
#ifdef __APPLE__
            result += "⌘";
#else
            result += "⊞"; // Windows key symbol (U+229E)
#endif
        }

        // Add key
        result += keyNameFromKeyCode(binding.key);

        return result;
    }

    KeyBinding KeybindingService::stringToBinding(String const& text)
    {
        if (text.isEmpty())
        {
            return KeyBinding{};
        }

        KeyBinding binding;
        String remainingText = text;

        // Parse Unicode modifier symbols first
        size_t pos = 0;
        while (pos < remainingText.getCount())
        {
            // Check for Unicode modifier symbols (multi-byte)
            if (pos + 2 < remainingText.getCount())
            {
                String symbol = remainingText.substring(pos, 3);
                if (symbol == "⌃") // Control
                {
                    binding.mods |= Mod::Control;
                    pos += 3;
                    continue;
                }
                else if (symbol == "⇧") // Shift
                {
                    binding.mods |= Mod::Shift;
                    pos += 3;
                    continue;
                }
                else if (symbol == "⌥") // Alt/Option
                {
                    binding.mods |= Mod::Alt;
                    pos += 3;
                    continue;
                }
                else if (symbol == "⌘") // Command
                {
                    binding.mods |= Mod::Super;
                    pos += 3;
                    continue;
                }
                else if (symbol == "⊞") // Windows key
                {
                    binding.mods |= Mod::Super;
                    pos += 3;
                    continue;
                }
            }
            break; // No more modifiers found
        }

        // If no Unicode symbols were found, try legacy format with '+' delimiters
        if (pos == 0 && text.contains('+'))
        {
            Vector<String> parts;
            std::stringstream ss{std::string(text)};
            std::string part;

            while (std::getline(ss, part, '+'))
            {
                parts.append(part);
            }

            if (parts.isEmpty())
            {
                return KeyBinding{};
            }

            // Process all parts except the last (which should be the key)
            for (size_t i = 0; i < parts.getCount() - 1; ++i)
            {
                String const& mod = parts[i];
                if (mod == "Ctrl")
                {
                    binding.mods |= Mod::Control;
                }
                else if (mod == "Shift")
                {
                    binding.mods |= Mod::Shift;
                }
                else if (mod == "Alt")
                {
                    binding.mods |= Mod::Alt;
                }
                else if (mod == "Command" || mod == "Win")
                {
                    binding.mods |= Mod::Super;
                }
            }

            // Process the key (last part)
            if (!parts.isEmpty())
            {
                String const& keyName = parts.back();

                // Simple key name to KeyCode mapping
                if (keyName.getCount() == 1 && keyName[0] >= 'A' && keyName[0] <= 'Z')
                {
                    binding.key = static_cast<KeyCode>(static_cast<int>(KeyCode::A) + (keyName[0] - 'A'));
                }
                else if (keyName == "Comma")
                {
                    binding.key = KeyCode::Comma;
                }
                else if (keyName == "Left")
                {
                    binding.key = KeyCode::Left;
                }
                else if (keyName == "Right")
                {
                    binding.key = KeyCode::Right;
                }
                else if (keyName == "Up")
                {
                    binding.key = KeyCode::Up;
                }
                else if (keyName == "Down")
                {
                    binding.key = KeyCode::Down;
                }
                else if (keyName == "Escape")
                {
                    binding.key = KeyCode::Escape;
                }
                else if (keyName.getCount() >= 2 && keyName[0] == 'F' && std::isdigit(keyName[1]))
                {
                    int fNumber = StringUtilities::toInt(keyName.substring(1));

                    if (fNumber >= 1 && fNumber <= 24)
                    {
                        binding.key = static_cast<KeyCode>(static_cast<int>(KeyCode::F1) + fNumber - 1);
                    }
                }
            }
        }
        else
        {
            // Parse key from Unicode format (remaining text after modifiers)
            String const keyName = remainingText.substring(pos);
            if (!keyName.isEmpty())
            {
                // Simple key name to KeyCode mapping
                if (keyName.getCount() == 1 && keyName[0] >= 'A' && keyName[0] <= 'Z')
                {
                    binding.key = static_cast<KeyCode>(static_cast<int>(KeyCode::A) + (keyName[0] - 'A'));
                }
                else if (keyName == "Comma")
                {
                    binding.key = KeyCode::Comma;
                }
                else if (keyName == "Left")
                {
                    binding.key = KeyCode::Left;
                }
                else if (keyName == "Right")
                {
                    binding.key = KeyCode::Right;
                }
                else if (keyName == "Up")
                {
                    binding.key = KeyCode::Up;
                }
                else if (keyName == "Down")
                {
                    binding.key = KeyCode::Down;
                }
                else if (keyName == "Escape")
                {
                    binding.key = KeyCode::Escape;
                }
                else if (keyName.getCount() >= 2 && keyName[0] == 'F' && std::isdigit(keyName[1]))
                {
                    int fNumber = StringUtilities::toInt(keyName.substring(1));

                    if (fNumber >= 1 && fNumber <= 24)
                    {
                        binding.key = static_cast<KeyCode>(static_cast<int>(KeyCode::F1) + fNumber - 1);
                    }
                }
            }
        }

        return binding;
    }

    void KeybindingService::beginCapture(std::function<void(KeyBinding)> onCaptured)
    {
        captureActive = true;
        captureCallback = std::move(onCaptured);
    }

    void KeybindingService::cancelCapture()
    {
        captureActive = false;
        captureCallback = nullptr;
    }

    bool KeybindingService::isCapturing() const
    {
        return captureActive;
    }

    bool KeybindingService::handleKeyEvent(KeyCode key, int mods)
    {
        if (!captureActive || !captureCallback)
        {
            return false;
        }

        KeyBinding binding{key, mods};
        captureCallback(binding);
        captureActive = false;
        captureCallback = nullptr;
        return true;
    }

    void KeybindingService::rebuildKeyComboMap()
    {
        keyComboToCommand.removeAll();

        for (auto const& [commandId, data] : commandBindings)
        {
            if (data.currentBinding.isValid())
            {
                int64 keyCombo = makeKeyComboKey(data.currentBinding.key, data.currentBinding.mods);
                keyComboToCommand[keyCombo] = commandId;
            }
        }
    }

    int64 KeybindingService::makeKeyComboKey(KeyCode key, int mods) const
    {
        return (static_cast<int64>(mods) << 32) | static_cast<int64>(key);
    }

    bool KeybindingService::isModifierKey([[maybe_unused]] KeyCode key)
    {
        // This would need to be implemented based on platform-specific key codes
        // For now, return false as we don't need this for our simplified implementation
        return false;
    }

    String KeybindingService::keyNameFromKeyCode(KeyCode key)
    {
        if (key >= KeyCode::A && key <= KeyCode::Z)
        {
            char c = 'A' + (static_cast<int>(key) - static_cast<int>(KeyCode::A));
            return String(1, c);
        }

        switch (key)
        {
            case KeyCode::Comma:
                return "Comma";
            case KeyCode::Left:
                return "Left";
            case KeyCode::Right:
                return "Right";
            case KeyCode::Up:
                return "Up";
            case KeyCode::Down:
                return "Down";
            case KeyCode::Escape:
                return "Escape";
            case KeyCode::F1:
                return "F1";
            case KeyCode::F2:
                return "F2";
            case KeyCode::F3:
                return "F3";
            case KeyCode::F4:
                return "F4";
            case KeyCode::F5:
                return "F5";
            case KeyCode::F6:
                return "F6";
            case KeyCode::F7:
                return "F7";
            case KeyCode::F8:
                return "F8";
            case KeyCode::F9:
                return "F9";
            case KeyCode::F10:
                return "F10";
            case KeyCode::F11:
                return "F11";
            case KeyCode::F12:
                return "F12";
            default:
                return "";
        }
    }

    bool KeybindingService::hasBinding(String const& commandId) const
    {
        return commandBindings.find(commandId) != commandBindings.end();
    }

    String KeybindingService::getMenuLabel(String const& commandId) const
    {
        if (commandService == nullptr)
        {
            return commandId;
        }

        auto const command = commandService->getRegistry()->getCommand(commandId);
        return (command != nullptr) ? command->title : commandId;
    }

    Vector<CommandInfo> KeybindingService::getCommands() const
    {
        Vector<CommandInfo> result;

        auto commands = commandService->getRegistry()->getCommands();

        for (auto const command : commands)
        {
            CommandInfo info{
                .id = command->id,
                .title = command->title,
                .icon = command->icon,
                .paletteTitle = command->paletteTitle,
            };
            result.append(info);
        }

        return result;
    }

    bool KeybindingService::execute(String const& commandId)
    {
        return commandService->executeCommand(commandId);
    }

    void KeybindingService::executeWithInput(String const& commandId)
    {
        auto windowService = MOSAIC_SERVICE(IWindowService);

        auto const command = commandService->getRegistry()->getCommand(commandId);
        if (command == nullptr)
        {
            return;
        }

        if (!command->acceptsArguments() || command->argumentRequirement == Mosaic::ArgumentRequirement::None)
        {
            commandService->executeCommand(commandId);
            return;
        }

        InputBoxOptions options{
            .title = "Command Arguments",
            .prompt = String("Command '") + command->title + "' arguments:",
            .placeHolder = "Enter value...",
            .modal = true,
        };

        auto thenable = windowService->showInputBox(options);

        thenable->onResolve(
            [this, commandId, command](String const& input)
            {
                if (command->argumentRequirement == Mosaic::ArgumentRequirement::Required && input.isEmpty())
                {
                    return;
                }

                CommandArguments args;
                if (!input.isEmpty())
                {
                    args = {input};
                }

                commandService->executeCommand(commandId, args);
            });

        thenable->onReject(
            [commandId]()
            {
                // User cancelled
            });
    }
}

MOSAIC_REGISTER_ENUM_TYPE(Mosaic::UI::KeyCode)
