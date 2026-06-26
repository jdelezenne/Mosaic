#pragma once

#include "LlmProvider.hpp"

namespace Mosaic
{
    struct ChatSession
    {
        String title;
        // Provider used by this session (Type name from TypeRegistry)
        String providerType;
        // Model identifier used for this session
        String model;
        Vector<Message> history;
        String input;
        bool sending = false;
        bool cancelRequested = false;  // flag to cancel ongoing request
        bool cancelling = false;       // flag indicating cancel in progress
        bool autoScroll = true;
        bool scrollToEnd = false;
        size_t lastKnownEntryCount = 0;
        int editingIndex = -1;
        bool focusPromptRequested = false;
        bool requestSend = false;               // set by input callback when Enter (without modifiers) is pressed
        bool selectAllPromptRequested = false;  // request select-all when focusing prompt (edit mode)

        // Responses API conversation state
        String lastResponseId;        // Track last response ID for conversation continuity
        bool useResponsesAPI = true;  // Toggle between Chat Completions and Responses API

        // Per-session assistant instructions
        String assistantInstructions;
        bool instructionsEditMode = false;
        String instructionsEditBuffer;

        // Streaming response state
        bool isStreaming = false;
        String streamingResponse;  // Accumulates partial response during streaming

        // Pending image attachments for the next user message
        Vector<String> pendingImagePaths;

        // Model operation selection (generic for all model types)
        LlmOperation selectedOperation = LlmOperation::Chat;  // Default operation for text models

        // API inspector entries for this session (request + response per entry)
        struct ApiLogEntry
        {
            double timeSec = 0.0;  // seconds since startup
            String endpointName;   // e.g., "responses" or last segment of path
            String model;          // model name used
            String requestJson;    // pretty JSON for key parameters/body
            size_t requestBytes = 0;
            String responseJson;  // pretty JSON of parsed response (or raw text)
            size_t responseBytes = 0;
            String parsedText;   // final message text extracted
            String status;       // "OK" or error message
            int statusCode = 0;  // optional HTTP status code if available
        };
        Vector<ApiLogEntry> apiLogs;
        int selectedApiIndex = -1;
        bool logScrollToEnd = true;

        // Visibility and usage metadata
        bool opened = true;             // Whether this session is currently opened as a tab/window
        double createdEpochSec = 0.0;   // Seconds since epoch when the session was created
        double lastUsedEpochSec = 0.0;  // Seconds since epoch when the session was last used
    };

    /// @brief Manages multiple chat sessions for ChatView
    class ChatSessionManager
    {
    private:
        Vector<ChatSession> sessions;
        int activeSession = 0;

    public:
        ChatSessionManager() = default;
        ~ChatSessionManager() = default;

        // Session lifecycle
        void initialize();
        int createNewSession(String const& title = "New Chat");
        void deleteSession(int index);
        void deleteAllOtherSessions();
        void clearActiveSession();

        // Session access
        ChatSession& getActiveSession();
        ChatSession const& getActiveSession() const;
        ChatSession& getSession(int index);
        ChatSession const& getSession(int index) const;

        // Session navigation
        void setActiveSession(int index);
        int getActiveSessionIndex() const
        {
            return activeSession;
        }
        int getSessionCount() const
        {
            return static_cast<int>(sessions.getCount());
        }
        bool isEmpty() const
        {
            return sessions.isEmpty();
        }

        // Session management
        void renameSession(int index, String const& newTitle);
        bool hasValidActiveSession() const;

        // Non-destructive open/close (preserve sessions in history)
        void openSession(int index);
        void closeSession(int index);
        void closeAllOtherSessions();

        // Destructive: remove all sessions
        void clearAllSessions();

        // Iterator support for range-based loops
        Vector<ChatSession>::iterator begin()
        {
            return sessions.begin();
        }
        Vector<ChatSession>::iterator end()
        {
            return sessions.end();
        }
        Vector<ChatSession>::const_iterator begin() const
        {
            return sessions.begin();
        }
        Vector<ChatSession>::const_iterator end() const
        {
            return sessions.end();
        }
    };
}
