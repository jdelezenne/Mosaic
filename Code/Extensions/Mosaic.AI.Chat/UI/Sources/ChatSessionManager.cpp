#include "ChatSessionManager.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"

#include <algorithm>
#include <chrono>

namespace Mosaic
{
    void ChatSessionManager::initialize()
    {
        // Create first session if none exist
        if (sessions.isEmpty())
        {
            createNewSession("New Chat");
        }
    }

    int ChatSessionManager::createNewSession(String const& title)
    {
        ChatSession newSession;
        newSession.title = title;
        newSession.opened = true;
        auto now = std::chrono::system_clock::now();
        auto epoch = std::chrono::duration_cast<std::chrono::seconds>(now.time_since_epoch()).count();
        newSession.createdEpochSec = static_cast<double>(epoch);
        newSession.lastUsedEpochSec = newSession.createdEpochSec;

        newSession.assistantInstructions = ExtensionSettings::get<String>("assistantInstructions");

        sessions.append(std::move(newSession));

        // Return index of newly created session
        return static_cast<int>(sessions.getCount()) - 1;
    }

    void ChatSessionManager::deleteSession(int index)
    {
        if (index < 0 || index >= static_cast<int>(sessions.getCount()))
            return;

        sessions.removeAt(sessions.begin() + index);

        // Handle active session adjustment
        if (sessions.isEmpty())
        {
            activeSession = 0;
        }
        else
        {
            // Keep activeSession valid
            activeSession = std::min(activeSession, static_cast<int>(sessions.getCount()) - 1);
        }
    }

    void ChatSessionManager::deleteAllOtherSessions()
    {
        if (sessions.isEmpty() || !hasValidActiveSession())
            return;

        // Keep only the active session
        ChatSession activeSessionCopy = std::move(sessions[activeSession]);
        sessions.removeAll();
        sessions.append(std::move(activeSessionCopy));
        activeSession = 0;
    }

    void ChatSessionManager::clearActiveSession()
    {
        if (hasValidActiveSession())
        {
            sessions[activeSession].history.removeAll();
            sessions[activeSession].input.removeAll();
            sessions[activeSession].apiLogs.removeAll();
            sessions[activeSession].scrollToEnd = true;
        }
    }

    ChatSession& ChatSessionManager::getActiveSession()
    {
        if (!hasValidActiveSession())
        {
            // Create a session if none exist
            if (sessions.isEmpty())
            {
                createNewSession("New Chat");
            }
            activeSession = 0;
        }
        return sessions[activeSession];
    }

    ChatSession const& ChatSessionManager::getActiveSession() const
    {
        // Const version - assumes valid state
        return sessions[activeSession];
    }

    ChatSession& ChatSessionManager::getSession(int index)
    {
        return sessions[index];
    }

    ChatSession const& ChatSessionManager::getSession(int index) const
    {
        return sessions[index];
    }

    void ChatSessionManager::setActiveSession(int index)
    {
        if (index >= 0 && index < static_cast<int>(sessions.getCount()))
        {
            bool sessionChanged = (activeSession != index);

            // Cancel edit modes in the previous session when switching
            if (sessionChanged && activeSession >= 0 && activeSession < static_cast<int>(sessions.getCount()))
            {
                ChatSession& prevSession = sessions[activeSession];

                // Cancel instructions edit mode
                if (prevSession.instructionsEditMode)
                {
                    prevSession.instructionsEditMode = false;
                    prevSession.instructionsEditBuffer.removeAll();
                }

                // Cancel any ongoing requests
                if (prevSession.sending || prevSession.cancelling)
                {
                    prevSession.cancelRequested = true;
                    prevSession.cancelling = true;  // Mark as cancelling to disable UI
                }

                // Cancel message edit mode
                if (prevSession.editingIndex >= 0)
                {
                    prevSession.editingIndex = -1;
                    prevSession.selectAllPromptRequested = false;
                    prevSession.input.removeAll();
                }
            }

            activeSession = index;

            // Focus input field when switching to a different session
            if (sessionChanged)
            {
                sessions[activeSession].focusPromptRequested = true;
            }
        }
    }

    void ChatSessionManager::renameSession(int index, String const& newTitle)
    {
        if (index >= 0 && index < static_cast<int>(sessions.getCount()))
        {
            sessions[index].title = newTitle.isEmpty() ? "New Chat" : newTitle;
        }
    }

    bool ChatSessionManager::hasValidActiveSession() const
    {
        return activeSession >= 0 && activeSession < static_cast<int>(sessions.getCount());
    }

    void ChatSessionManager::openSession(int index)
    {
        if (index >= 0 && index < static_cast<int>(sessions.getCount()))
        {
            sessions[index].opened = true;
            setActiveSession(index);
        }
    }

    void ChatSessionManager::closeSession(int index)
    {
        if (index < 0 || index >= static_cast<int>(sessions.getCount()))
            return;

        sessions[index].opened = false;

        if (activeSession == index)
        {
            // Try to focus another opened session
            for (int i = 0; i < static_cast<int>(sessions.getCount()); ++i)
            {
                if (sessions[i].opened)
                {
                    activeSession = i;
                    return;
                }
            }
        }
    }

    void ChatSessionManager::closeAllOtherSessions()
    {
        if (!hasValidActiveSession())
            return;

        for (int i = 0; i < static_cast<int>(sessions.getCount()); ++i)
        {
            if (i != activeSession)
                sessions[i].opened = false;
        }
    }

    void ChatSessionManager::clearAllSessions()
    {
        sessions.removeAll();
        activeSession = 0;
    }
}
