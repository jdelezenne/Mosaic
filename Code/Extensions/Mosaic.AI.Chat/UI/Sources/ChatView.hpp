#pragma once

#include "ChatSessionManager.hpp"
#include "ChatStorageService.hpp"
#include "LlmProvider.hpp"

#include "Mosaic/UI/IWindowService.hpp"
#include "Mosaic/UI/ImageCache.hpp"
#include "Mosaic/UI/LoadingSpinner.hpp"
#include "Mosaic/UI/ToolView.hpp"

#include "Mosaic/Core/Pointers.hpp"

#include <nlohmann/json.hpp>

namespace Mosaic
{
    class TtsProvider;

    class ChatView final : public UI::ToolView
    {
    private:
        ChatSessionManager sessionManager;

        // Helper functions
        int renamingIndex = -1;
        String renameBuffer;
        bool renameFocusPending = false;

        // Top header rename for dock tab title
        bool renamingTitle = false;
        String titleBuffer;

        // LLM Provider (managed by ProviderService)
        LlmProvider* llmProvider = nullptr;

        // Provider information for this specific chat session
        String sessionProviderType;   // The provider type used when this chat was created
        bool providerLocked = false;  // Whether this session's provider is locked to its creation provider

        // Settings cache
        String model;
        bool enableStreaming = true;

        // Visuals
        float bubblePadding = 8.0f;
        float bubbleRounding = 10.0f;
        // Colors from settings
        ImVec4 colorUserBg = ImVec4(0.20f, 0.45f, 0.95f, 0.25f);
        ImVec4 colorUserBorder = ImVec4(0.20f, 0.45f, 0.95f, 0.60f);
        ImVec4 colorUserText = ImVec4(0.90f, 0.95f, 1.00f, 1.00f);
        ImVec4 colorAssistantBg = ImVec4(0.25f, 0.25f, 0.25f, 0.35f);
        ImVec4 colorAssistantBorder = ImVec4(0.50f, 0.50f, 0.50f, 0.50f);
        ImVec4 colorAssistantText = ImVec4(0.85f, 0.85f, 0.85f, 1.00f);

        // Local docking state
        ImGuiID innerDockspaceId = 0;
        ImGuiID centerDockId = 0;
        ImGuiID rightDockId = 0;
        bool innerDockInitialized = false;
        ImGuiWindowClass windowClass;
        bool windowClassInitialized = false;
        bool renamePopupOpen = false;

        // Rendering context (which session is currently rendering)
        int currentlyRenderingSessionIndex = -1;

        // Ephemeral selection cache for context menu actions
        String lastBubbleSelection;
        int lastBubbleSelectionMessageIndex = -1;

        // WindowService for dialogs
        Mosaic::UI::IWindowService* windowService = nullptr;

        // Rename dialog state
        int renameModalSessionIndex = -1;

        // Input callback plumbing
        struct PromptCallbackUserData
        {
            ChatView* self;
            int sessionIndex;
        };
        static int PromptCharFilter(ImGuiInputTextCallbackData* data);

        // Models list / enumeration
        Vector<LlmModel> availableModels;
        bool modelsLoading = false;
        bool modelsFetched = false;
        String modelsError;
        void requestModelsRefresh();

        // Views toggles
        bool showApiInspectorPanel = false;
        bool showInstructionsPanel = true;
        bool showHistoryPanel = false;
        int selectedHistoryIndex = -1;
        int pendingFocusSessionIndex = -1;
        void renderApiInspectorForSession(ChatSession& s, int sessionIndex);
        void renderInstructionsPanel();
        void renderHistoryPanel();

        // API inspector layout (horizontal split: top list height)
        float apiInspectorTopHeight = 240.0f;

        // Loading spinner for typing indicator
        mutable Mosaic::LoadingSpinner typingSpinner;
        mutable std::unique_ptr<ImageCache> imageCache;

        // TTS support
        void speakText(String const& text, int messageIndex);
        void stopSpeaking();
        bool isSpeaking() const;
        bool isMessageSpeaking(int messageIndex) const;
        TtsProvider* getTTSProvider() const;
        LlmProvider* getLlmProvider() const;

        // Speaking state tracking
        int currentlySpeakingMessageIndex = -1;
        double speakingStartTime = 0.0;

        // Cached TTS provider instance (reused across calls)
        mutable std::unique_ptr<TtsProvider> ttsProvider;
        mutable TypeId cachedTtsProviderId;

        // Chat persistence
        std::unique_ptr<ChatStorageService> storageService;

    public:
        ChatView();

        // Provider management
        void initializeProvider();

        ~ChatView() override;

        bool initialize() override;
        void finalize() override;
        protected:
        void renderContent() override;
        void renderToolBar() override;
        void onKeyPressed(int key, int mods) override;

    private:
        void sendMessageForSession(int index, String const& prompt);
        void resendAfterEdit(int index, int editedIndex);
        void appendAssistant(int index, String const& text);
        void appendUser(int index, String const& text);

        // Chat persistence helpers
        void autoSaveSessions();

        // Provider interaction helpers
        void onModelsReceived(LlmResult result, Vector<LlmModel> models);
        void onMessageReceived(int sessionIndex, LlmResult result, String response, String responseId);
        void onStreamingChunk(int sessionIndex, LlmStreamingChunk chunk);
        void onApiLogReceived(int sessionIndex, LlmApiLogEntry logEntry);
        void loadSettings();
        int getLineCount(String const& text) const;

        // Helper to map provider type names to extension IDs
        void renderMessageBubble(Message const& m, float availWidth, int messageIndex);
        void renderTabBar();
        void newSession();
        void closeActiveSession();
        void closeOtherSessions();
        void openChatSettings();
        void openChatSettingsToCategory(String const& categoryId);
        void openSelectedProviderSettings();
        void renderMessageBubbleWithTTS(Message const& m, float availWidth, int messageIndex);

        // Helpers
        static String formatRelativeAgo(double epochSec);
        void promptRenameSession(int sessionIndex);
    };
}
