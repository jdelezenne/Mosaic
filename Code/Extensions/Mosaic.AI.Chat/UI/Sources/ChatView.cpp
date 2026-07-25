#include "ChatView.hpp"
#include "ChatSessionManager.hpp"

#include "TtsProvider.hpp"
#include "TtsSettings.hpp"

#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Core/TypeInfo/TypeRegistry.hpp"
#include "Mosaic/Extensions/ExtensionService.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/NotificationService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/UI/Codicon/Constants.hpp"
#include "Mosaic/UI/ColorConversion.hpp"
#include "Mosaic/UI/LoadingSpinner.hpp"
#include "Mosaic/UI/ToolBarLayout.hpp"
#include "Mosaic/UI/ViewService.hpp"

#include <algorithm>
#include <chrono>

namespace Mosaic
{
    namespace
    {
        struct CapabilityIcon
        {
            const char* icon;
            const char* tooltip;
        };

        struct OperationDisplayInfo
        {
            LlmOperation operation;
            const char* name;
            const char* description;
            const char* icon;
        };

        CapabilityIcon getCapabilityIcon(LlmCapability capability)
        {
            switch (capability)
            {
                case LlmCapability::Text:
                    return {Mosaic::UI::Codicon::FileText, "Text generation and chat"};
                case LlmCapability::Vision:
                    return {Mosaic::UI::Codicon::Eye, "Image understanding and analysis"};
                case LlmCapability::FunctionCalling:
                    return {Mosaic::UI::Codicon::Tools, "Function and tool calling"};
                case LlmCapability::ImageGeneration:
                    return {Mosaic::UI::Codicon::Paintcan, "Image generation and creation"};
                case LlmCapability::SpeechToText:
                    return {Mosaic::UI::Codicon::Mic, "Speech to text transcription"};
                case LlmCapability::TextToSpeech:
                    return {Mosaic::UI::Codicon::Megaphone, "Text to speech synthesis"};
                case LlmCapability::Embedding:
                    return {Mosaic::UI::Codicon::Project, "Text embeddings for similarity"};
                case LlmCapability::Moderation:
                    return {Mosaic::UI::Codicon::Shield, "Content moderation and safety"};
                default:
                    return {Mosaic::UI::Codicon::Question, "Unknown capability"};
            }
        }

        OperationDisplayInfo getOperationDisplayInfo(LlmOperation operation)
        {
            switch (operation)
            {
                case LlmOperation::Generate:
                    return {LlmOperation::Generate, "Generate", "Generate new image from text", Mosaic::UI::Codicon::Paintcan};
                case LlmOperation::Edit:
                    return {LlmOperation::Edit, "Edit", "Edit existing image with mask", Mosaic::UI::Codicon::Tools};
                case LlmOperation::Variation:
                    return {LlmOperation::Variation, "Variation", "Create variation of image", Mosaic::UI::Codicon::Copy};
                case LlmOperation::Chat:
                    return {LlmOperation::Chat, "Chat", "Interactive conversation", Mosaic::UI::Codicon::Comment};
                case LlmOperation::Complete:
                    return {LlmOperation::Complete, "Complete", "Text completion", Mosaic::UI::Codicon::SymbolText};
                case LlmOperation::Transcribe:
                    return {LlmOperation::Transcribe, "Transcribe", "Convert speech to text", Mosaic::UI::Codicon::Mic};
                case LlmOperation::Synthesize:
                    return {LlmOperation::Synthesize, "Synthesize", "Convert text to speech", Mosaic::UI::Codicon::Megaphone};
                case LlmOperation::Embed:
                    return {LlmOperation::Embed, "Embed", "Generate text embeddings", Mosaic::UI::Codicon::Project};
                default:
                    return {LlmOperation::Chat, "Unknown", "Unknown operation", Mosaic::UI::Codicon::Question};
            }
        }
    }

    ChatView::ChatView()
        : ToolView(UI::ViewLayoutFlags::None)
        , typingSpinner(SpinnerStyle::TypingDots)
    {
        typingSpinner.setTypingDotsConfiguration(6.0f, 1.2f);

        // Capture the provider type at creation time for this session
        if (auto* ss = MOSAIC_SERVICE(SettingsService))
        {
            sessionProviderType = ss->get<String>("Mosaic.AI.Chat/llmProvider");
        }
        else
        {
            sessionProviderType = {};
        }

        initializeProvider();
        providerLocked = true; // Lock this session to its creation provider
    }

    ChatView::~ChatView()
    {
        ttsProvider.reset();
        cachedTtsProviderId = {};
    }

    void ChatView::initializeProvider()
    {
        llmProvider = getLlmProvider();
        if (llmProvider)
        {
            // Mirror provider configuration into local state and ensure provider is configured
            LlmConfiguration cfg = llmProvider->getConfiguration();
            model = cfg.model;
            enableStreaming = cfg.enableStreaming;
            llmProvider->configure(cfg);
        }
    }

    bool ChatView::initialize()
    {
        windowService = MOSAIC_SERVICE(UI::IWindowService);

        loadSettings();

        if (imageCache == nullptr)
        {
            if (SystemService* systemService = MOSAIC_SERVICE(SystemService))
            {
                imageCache = std::make_unique<ImageCache>(systemService);
            }
        }

        if (SystemService* systemService = MOSAIC_SERVICE(SystemService))
        {
            String appDataDirectory = systemService->getAppDataDirectory("Mosaic");
            storageService = std::make_unique<ChatStorageService>(appDataDirectory);

            if (!storageService->initialize())
            {
                MOSAIC_LOG_WARNING("AI.Chat", "Failed to initialize storage service");
                storageService.reset();
            }
        }

        // Try to load existing sessions first
        bool sessionsLoaded = false;
        if (storageService)
        {
            auto loadResult = storageService->loadSessions();
            if (loadResult.success && !loadResult.sessions.isEmpty())
            {
                // Load sessions from storage
                sessionManager = ChatSessionManager();
                for (auto& session : loadResult.sessions)
                {
                    sessionManager.createNewSession(session.title);
                    int sessionIndex = sessionManager.getSessionCount() - 1;
                    sessionManager.getSession(sessionIndex) = std::move(session);
                }

                sessionManager.setActiveSession(loadResult.activeSessionIndex);
                sessionsLoaded = true;
                MOSAIC_LOG_INFO("AI.Chat", "Restored {} chat sessions from storage", loadResult.sessions.getCount());
            }
            else if (!loadResult.success)
            {
                MOSAIC_LOG_WARNING("AI.Chat", "Failed to load sessions: {}", loadResult.error);
            }
        }

        // Fallback to creating new session if no sessions were loaded
        LlmConfiguration currentConfig = llmProvider ? llmProvider->getConfiguration() : LlmConfiguration{};
        if (!sessionsLoaded && sessionManager.isEmpty() && !currentConfig.apiKey.isEmpty())
        {
            sessionManager.initialize();

            if (sessionManager.hasValidActiveSession())
            {
                ChatSession& firstSession = sessionManager.getActiveSession();
                if (SettingsService* settings = MOSAIC_SERVICE(SettingsService))
                {
                    String globalInstructions = ExtensionSettings::get<String>("assistantInstructions");

                    if (!globalInstructions.isEmpty() && firstSession.assistantInstructions.isEmpty())
                    {
                        firstSession.assistantInstructions = globalInstructions;
                    }
                }
            }
        }

        // Enumerate models on first open (cached for view lifetime)
        if (!modelsFetched && !modelsLoading)
        {
            requestModelsRefresh();
        }

        // Focus input field when opening chat window
        if (sessionManager.hasValidActiveSession())
        {
            sessionManager.getActiveSession().focusPromptRequested = true;
        }
        return true;
    }

    void ChatView::finalize()
    {
        // Save chat sessions before shutdown (including empty sessions to clear persisted history)
        if (storageService)
        {
            auto saveResult = storageService->saveSessions(sessionManager);
            if (saveResult.success)
            {
                MOSAIC_LOG_INFO("AI.Chat", "Chat sessions saved successfully");
            }
            else
            {
                MOSAIC_LOG_ERROR("AI.Chat", "Failed to save chat sessions: {}", saveResult.error);
            }
        }

        storageService.reset();
    }

    void ChatView::autoSaveSessions()
    {
        if (!storageService || sessionManager.isEmpty())
        {
            return;
        }

        storageService->saveSessionsAsync(sessionManager);
    }

    void ChatView::onStreamingChunk(int sessionIndex, LlmStreamingChunk chunk)
    {
        if (sessionIndex < 0 || sessionIndex >= sessionManager.getSessionCount())
            return;

        ChatSession& session = sessionManager.getSession(sessionIndex);

        MOSAIC_LOG_DEBUG("AI.Chat", "Processing chunk for session {}: '{}'", sessionIndex, chunk.content);

        if (!chunk.content.isEmpty())
        {
            // Create assistant message on first content (if not already created)
            if (session.history.isEmpty() || session.history.back().role != "assistant")
            {
                session.history.append({"assistant", ""});
                session.isStreaming = true;
                session.streamingResponse.removeAll();
                MOSAIC_LOG_DEBUG("AI.Chat", "Created assistant message for streaming content");
            }

            // Update the streaming response
            session.streamingResponse += chunk.content;
            session.history.back().text = session.streamingResponse;
            session.scrollToEnd = true;
        }

        // Update response ID if provided (for conversation tracking)
        if (!chunk.responseId.isEmpty())
        {
            session.lastResponseId = chunk.responseId;
        }

        if (chunk.isComplete)
        {
            MOSAIC_LOG_DEBUG("AI.Chat", "Streaming completion detected for session {}", sessionIndex);
            session.isStreaming = false;

            // Auto-save the completed response
            autoSaveSessions();

            // Check auto-speak setting for the completed response
            if (auto* settings = MOSAIC_SERVICE(SettingsService))
            {
                bool autoSpeak = ExtensionSettings::get<bool>("ui/autoSpeak");
                if (autoSpeak && getTTSProvider() && !session.streamingResponse.isEmpty())
                {
                    int messageIndex = static_cast<int>(session.history.getCount()) - 1;
                    speakText(session.streamingResponse, messageIndex);
                }
            }
        }
    }

    void ChatView::onMessageReceived(int sessionIndex, LlmResult result, String response, String responseId)
    {
        if (sessionIndex < 0 || sessionIndex >= sessionManager.getSessionCount())
            return;

        ChatSession& session = sessionManager.getSession(sessionIndex);
        session.sending = false;
        session.cancelRequested = false;
        session.cancelling = false;

        if (result.success)
        {
            // Update response ID for conversation tracking
            if (!responseId.isEmpty())
            {
                session.lastResponseId = responseId;
            }

            // Add assistant response
            if (!response.isEmpty())
            {
                appendAssistant(sessionIndex, response);
            }
        }
        else
        {
            // Show error notification instead of adding to chat history
            if (auto* notificationService = MOSAIC_SERVICE(NotificationService))
            {
                notificationService->addNotification("AI Chat Error",
                                                     String("Failed to send message: ") + result.error,
                                                     NotificationType::Error);
            }
        }
    }

    void ChatView::onApiLogReceived(int sessionIndex, LlmApiLogEntry logEntry)
    {
        if (sessionIndex < 0 || sessionIndex >= sessionManager.getSessionCount())
            return;

        // Convert to ChatSession::ApiLogEntry format for compatibility
        ChatSession::ApiLogEntry apiEntry;
        apiEntry.timeSec = logEntry.timeSec;
        apiEntry.endpointName = logEntry.endpointName;
        apiEntry.model = logEntry.model;
        apiEntry.requestJson = logEntry.requestJson;
        apiEntry.requestBytes = logEntry.requestBytes;
        apiEntry.responseJson = logEntry.responseJson;
        apiEntry.responseBytes = logEntry.responseBytes;
        apiEntry.parsedText = logEntry.parsedText;
        apiEntry.status = logEntry.status;
        apiEntry.statusCode = logEntry.statusCode;

        ChatSession& session = sessionManager.getSession(sessionIndex);
        session.apiLogs.append(std::move(apiEntry));

        // Auto-select the most recent entry in inspector
        session.selectedApiIndex = static_cast<int>(session.apiLogs.getCount()) - 1;
    }

    void ChatView::renderContent()
    {
        renderToolBar();

        if (!llmProvider)
        {
            initializeProvider();
        }

        // Check if provider selection changed; model/streaming are provider-scoped
        String const newLlmProvider = [&]()
        {
            if (auto* ss = MOSAIC_SERVICE(SettingsService))
                return ss->get<String>("Mosaic.AI.Chat/llmProvider");
            return String();
        }();
        String newModel = model;
        bool newStreaming = enableStreaming;
        if (llmProvider)
        {
            LlmConfiguration pcfg = llmProvider->getConfiguration();
            newModel = pcfg.model;
            newStreaming = pcfg.enableStreaming;
        }

        // Only reinitialize provider if this session is not locked to a specific provider
        // (i.e., for new sessions or when provider settings change for unlocked sessions)
        static String lastLlmProvider;
        if (newLlmProvider != lastLlmProvider && !providerLocked)
        {
            lastLlmProvider = newLlmProvider;
            initializeProvider();
            requestModelsRefresh();
            // Load provider-managed defaults via LlmProvider
            if (llmProvider)
            {
                String m = llmProvider->getDefaultModel();
                if (!m.isEmpty())
                    model = m;
                enableStreaming = llmProvider->getDefaultEnableStreaming();
            }

            if (sessionManager.hasValidActiveSession())
            {
                sessionManager.getActiveSession().providerType = newLlmProvider;
            }
        }

        if (newModel != model && !newModel.isEmpty())
        {
            model = newModel;
            if (llmProvider)
            {
                llmProvider->setDefaultModel(model);
            }
        }

        if (newStreaming != enableStreaming)
        {
            enableStreaming = newStreaming;
            if (llmProvider)
            {
                llmProvider->setDefaultEnableStreaming(enableStreaming);
            }
        }

        // If no provider or invalid config, show guidance instead of the dockspace/content
        if (!llmProvider)
        {
            if (ImGui::beginChild("AIChatInvalidProvider", ImVec2(0, 0), ImGui::ChildFlags::None))
            {
                ImGui::dummy(ImVec2(0, 8));
                ImGui::textWrapped("Select an LLM provider in Settings to start chatting.");
                ImGui::dummy(ImVec2(0, 6));
                if (ImGui::button("Open Chat Settings"))
                {
                    openChatSettings();
                }
            }
            ImGui::endChild();
            return;
        }

        // Validate selected provider configuration
        LlmConfiguration providerConfig = llmProvider->getConfiguration();

        if (!llmProvider->validateConfiguration(providerConfig))
        {
            if (ImGui::beginChild("AIChatInvalidConfig", ImVec2(0, 0), ImGui::ChildFlags::None))
            {
                ImGui::dummy(ImVec2(0, 8));
                ImGui::textWrapped("Configure your selected LLM provider to continue.");
                ImGui::dummy(ImVec2(0, 6));
                if (ImGui::button("Open Provider Settings"))
                {
                    openSelectedProviderSettings();
                }
            }
            ImGui::endChild();
            return;
        }

        // Local dockspace filling remaining content (with default right split)
        if (!windowClassInitialized)
        {
            windowClass.ClassId = ImGui::getID((getId() + String("_AIChatWindowClass")));
            windowClass.DockingAllowUnclassed = false;
            windowClassInitialized = true;
        }
        ImGuiID dockId = innerDockspaceId;
        if (dockId == 0)
        {
            // Make dock id unique per instance using stable keys so it persists across runs
            String dockName = String("AIChatDock::") + getId();
            innerDockspaceId = ImGui::getID(dockName);
            dockId = innerDockspaceId;
        }

        if (!innerDockInitialized)
        {
            ImGui::DockBuilderRemoveNode(dockId);
            ImGui::DockBuilderAddNode(dockId, ImGuiDockNodeFlags_None);
            ImVec2 dockSize = ImGui::getContentSize();
            if (dockSize.x <= 0.0f || dockSize.y <= 0.0f)
            {
                ImVec2 winSize = ImGui::GetWindowSize();
                if (winSize.x > 0.0f && winSize.y > 0.0f)
                {
                    dockSize = winSize;
                }
                else if (ImGuiViewport* vp = ImGui::GetMainViewport())
                {
                    dockSize = vp->WorkSize;
                }
                else
                {
                    dockSize = ImVec2(800.0f, 600.0f);
                }
            }
            ImGui::DockBuilderSetNodeSize(dockId, dockSize);

            ImGuiID remaining = dockId;
            rightDockId = ImGui::DockBuilderSplitNode(remaining, ImGuiDir_Right, 0.33f, nullptr, &remaining);
            centerDockId = remaining;

            if (!sessionManager.isEmpty())
            {
                for (int i = 0; i < sessionManager.getSessionCount(); ++i)
                {
                    ChatSession const& session = sessionManager.getSession(i);

                    if (!session.opened)
                        continue;
                    String title = (session.title.isEmpty() ? String("New Chat") : session.title) + "###AIChatSession-" + StringUtilities::toString(i) + "-" + getId();
                    ImGui::DockBuilderDockWindow(title.asPointer(), centerDockId);
                }
            }
            // Side panels
            ImGui::DockBuilderDockWindow("🧪 API Inspector###AIChatApiInspector", rightDockId);
            ImGui::DockBuilderDockWindow("📝 Instructions###AIChatInstructions", rightDockId);
            ImGui::DockBuilderDockWindow("🕘 History###AIChatHistory", rightDockId);

            ImGui::DockBuilderFinish(dockId);
            innerDockInitialized = true;
        }

        // Guard: only call DockSpace once per frame for a given ID
        ImGuiDockNode* node = ImGui::DockBuilderGetNode(dockId);
        bool allowDockSpace = true;
        if (node != nullptr)
        {
            ImGuiContext* g = ImGui::GetCurrentContext();
            if (node->LastFrameActive == g->FrameCount)
                allowDockSpace = false;
        }

        if (allowDockSpace)
            ImGui::DockSpace(dockId, ImVec2(0.0f, 0.0f), ImGuiDockNodeFlags_PassthruCentralNode, &windowClass);

        // Ensure Chat sub-windows remain in the local dockspace after global ini restore
        {
            auto ensureInLocalDock = [&](String const& windowName, ImGuiID preferredDockId)
            {
                ImGuiWindow* w = ImGui::findWindowByName(windowName);
                if (w == nullptr || w->DockNode == nullptr)
                {
                    return;
                }
                ImGuiDockNode* n = w->DockNode;
                bool inLocal = false;
                while (n != nullptr)
                {
                    if (n->ID == dockId)
                    {
                        inLocal = true;
                        break;
                    }
                    n = n->ParentNode;
                }
                if (!inLocal)
                {
                    ImGui::DockBuilderDockWindow(windowName.asPointer(), preferredDockId != 0 ? preferredDockId : dockId);
                }
            };

            // Sessions
            if (!sessionManager.isEmpty())
            {
                for (int i = 0; i < sessionManager.getSessionCount(); ++i)
                {
                    ChatSession const& session = sessionManager.getSession(i);

                    if (!session.opened)
                        continue;
                    String title = (session.title.isEmpty() ? String("New Chat") : session.title) + "###AIChatSession-" + StringUtilities::toString(i) + "-" + getId();
                    ensureInLocalDock(title, centerDockId != 0 ? centerDockId : dockId);
                }
            }

            // Side panels
            if (showApiInspectorPanel)
            {
                ensureInLocalDock("🧪 API Inspector###AIChatApiInspector", rightDockId != 0 ? rightDockId : dockId);
            }

            if (showInstructionsPanel)
            {
                ensureInLocalDock("📝 Instructions###AIChatInstructions", rightDockId != 0 ? rightDockId : dockId);
            }

            if (showHistoryPanel)
            {
                ensureInLocalDock("🕘 History###AIChatHistory", rightDockId != 0 ? rightDockId : dockId);
            }

            // Apply any queued docking operations
            ImGui::DockBuilderFinish(dockId);
        }

        // Bring-to-front focus if requested (from history open)
        if (pendingFocusSessionIndex >= 0 && pendingFocusSessionIndex < sessionManager.getSessionCount())
        {
            String focusTitle = (sessionManager.getSession(pendingFocusSessionIndex).title.isEmpty()
                                     ? String("New Chat")
                                     : sessionManager.getSession(pendingFocusSessionIndex).title) +
                                "###AIChatSession-" + StringUtilities::toString(pendingFocusSessionIndex) + "-" + getId();
            ImGui::FocusWindow(ImGui::findWindowByName(focusTitle.asPointer()));
            pendingFocusSessionIndex = -1;
        }

        // Render each chat as its own dockable window (tabs appear in local dockspace)
        int pendingCloseTab = -1;
        int pendingCloseOthers = -1;
        for (int i = 0; i < sessionManager.getSessionCount();)
        {
            if (!sessionManager.getSession(i).opened)
            {
                ++i;
                continue;
            }
            currentlyRenderingSessionIndex = i;
            ChatSession& s = sessionManager.getSession(i);
            bool open = true;
            String winTitle = (s.title.isEmpty() ? String("New Chat") : s.title) + "###AIChatSession-" + StringUtilities::toString(i) + "-" + getId();
            // Ensure new windows dock into the local dockspace instead of floating
            ImGui::setNextWindowDockID(centerDockId != 0 ? centerDockId : innerDockspaceId, ImGui::Cond::Appearing);
            ImGui::setNextWindowClass(&windowClass);
            if (ImGui::begin(winTitle, &open, ImGui::WindowFlags::NoCollapse | ImGui::WindowFlags::NoScrollbar | ImGui::WindowFlags::NoScrollWithMouse))
            {
                // (toolbar houses the actions menu for the active session)

                // Update active session based on which docked window/tab is focused
                if (ImGui::isWindowFocused(ImGui::FocusedFlags::RootAndChildWindows))
                {
                    sessionManager.setActiveSession(i);
                }

                // Dock tab context menu: right-click over the dock tab bar area
                if (ImGuiWindow* w = ImGui::GetCurrentWindow())
                {
                    if (w->DockNode)
                    {
                        if (w->DockNode->TabBar)
                        {
                            ImGuiTabBar* tb = w->DockNode->TabBar;

                            if (ImGui::isMouseClicked(ImGui::MouseButton::Right))
                            {
                                ImVec2 mp = ImGui::GetMousePos();
                                ImRect rect = tb->BarRect;
                                if (rect.Contains(mp))
                                {
                                    // Make this tab active when right-clicking on it
                                    sessionManager.setActiveSession(i);
                                    ImGui::openPopup("ChatDockTabContext");
                                }
                            }
                        }
                        else
                        {
                            // Fallback: when only one tab exists, the tab bar is hidden; allow right-click anywhere in the window to open menu
                            if (ImGui::isMouseClicked(ImGui::MouseButton::Right) && ImGui::isWindowHovered())
                            {
                                // Make this tab active when right-clicking on it
                                sessionManager.setActiveSession(i);
                                ImGui::openPopup("ChatDockTabContext");
                            }
                        }
                    }
                }
                if (ImGui::beginPopup("ChatDockTabContext"))
                {
                    if (ImGui::menuItem((String(UI::Codicon::X) + " Close Tab")))
                    {
                        pendingCloseTab = i; // defer actual close to after rendering loop
                    }

                    if (ImGui::menuItem((String(UI::Codicon::CloseAll) + " Close Others"), nullptr, false, sessionManager.getSessionCount() > 1))
                    {
                        pendingCloseOthers = i; // defer to after loop
                    }

                    ImGui::separator();

                    if (ImGui::menuItem((String(UI::Codicon::Edit) + " Rename...")))
                    {
                        if (windowService)
                        {
                            UI::InputBoxOptions options;
                            options.title = "Rename Chat";
                            options.value = s.title.isEmpty() ? String("New Chat") : s.title;
                            options.modal = true;

                            int sessionIndex = i;
                            auto thenable = windowService->showInputBox(options);
                            thenable->onResolve([this, sessionIndex](String const& newName)
                                                {
                                                    if (!newName.isEmpty() && sessionIndex >= 0 && sessionIndex < sessionManager.getSessionCount())
                                                    {
                                                        sessionManager.renameSession(sessionIndex, newName);
                                                        autoSaveSessions();
                                                    }
                                                });
                        }
                    }
                    ImGui::endPopup();
                }

                ImGuiStyle const& style = ImGui::getStyle();
                float const boxHeight = ImGui::GetFrameHeight();

                float const availY = ImGui::getContentSize().y;
                float const comboRowHeight = ImGui::GetFrameHeightWithSpacing();
                float const thumbSizePreview = 48.0f;
                float const attachmentPreviewHeight = (!s.pendingImagePaths.isEmpty() ? (4.0f + thumbSizePreview + 6.0f + style.ItemSpacing.y) : 0.0f);
                float const chatHeight = std::max(0.0f, availY - boxHeight - style.ItemSpacing.y - comboRowHeight - attachmentPreviewHeight);
                ImGui::beginChild("history", ImVec2(0, chatHeight), ImGui::ChildFlags::None, ImGui::WindowFlags::HorizontalScrollbar);

                for (int mi = 0; mi < (int)s.history.getCount(); ++mi)
                {
                    auto const& m = s.history[mi];
                    float const avail = ImGui::getContentSize().x;
                    renderMessageBubble(m, avail, mi);
                    ImGui::dummy(ImVec2(0, 4));
                }

                // Show typing indicator when waiting for response or waiting for first streaming content
                if (s.sending && (!s.isStreaming || (s.isStreaming && (s.history.isEmpty() || s.history.back().role != "assistant"))))
                {
                    typingSpinner.update();

                    float const avail = ImGui::getContentSize().x;
                    float const bubbleWidth = 40.0f;
                    float const bubbleHeight = 30.0f;
                    float const xOffset = 0.0f;
                    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + xOffset);

                    ImVec2 const cursorPos = ImGui::GetCursorScreenPos();
                    ImVec2 const bubbleMin = cursorPos;
                    ImVec2 const bubbleMax = ImVec2(cursorPos.x + bubbleWidth, cursorPos.y + bubbleHeight);
                    ImDrawList* drawList = ImGui::GetWindowDrawList();
                    drawList->AddRectFilled(bubbleMin, bubbleMax, ImGui::ColorConvertFloat4ToU32(colorAssistantBg), bubbleRounding);
                    drawList->AddRect(bubbleMin, bubbleMax, ImGui::ColorConvertFloat4ToU32(colorAssistantBorder), bubbleRounding);

                    ImVec2 const spinnerCenter = ImVec2((bubbleMin.x + bubbleMax.x) * 0.5f, (bubbleMin.y + bubbleMax.y) * 0.5f);
                    typingSpinner.render(spinnerCenter, 1.5f);

                    ImGui::dummy(ImVec2(bubbleWidth, bubbleHeight));
                    ImGui::dummy(ImVec2(0, 4));
                }

                // Auto-scroll logic
                size_t const entryCount = s.history.getCount();
                bool atBottom = ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 2.0f;
                if (s.scrollToEnd || (s.autoScroll && (atBottom || s.lastKnownEntryCount != entryCount)))
                {
                    ImGui::SetScrollHereY(1.0f);
                    s.scrollToEnd = false;
                }
                s.lastKnownEntryCount = entryCount;
                ImGui::endChild();

                ImGui::InputTextFlags flags = ImGui::InputTextFlags::EnterReturnsTrue;
                ImGui::setNextItemWidth(-1);
                bool const modelsReady = modelsFetched && !modelsLoading && modelsError.isEmpty() && !availableModels.isEmpty();
                bool const hasImages = !s.pendingImagePaths.isEmpty();
                bool const hasInputOrImages = !StringUtilities::trimmed(s.input).isEmpty() || hasImages;
                auto isVisionModel = [](String const& m) -> bool
                {
                    String id = m;

                    for (auto& c : id)
                    {
                        c = (char)tolower(c);
                    }

                    // Heuristic keywords for multimodal models (expandable)
                    static const char* keywords[] = {
                        "gpt-5",
                        "gpt-4o",
                        "4.1",
                        "omni",
                        "o3",
                    };

                    for (auto* k : keywords)
                    {
                        if (id.findFirst(k) != String::InvalidIndex)
                        {
                            return true;
                        }
                    }

                    return false;
                };

                bool const modelSupportsImages = isVisionModel(model);
                bool const canSend = modelsReady && !s.sending && !s.cancelling && hasInputOrImages && (!hasImages || modelSupportsImages);

                if (s.focusPromptRequested && modelsReady)
                {
                    ImGui::SetKeyboardFocusHere();
                    s.focusPromptRequested = false;

                    if (s.selectAllPromptRequested)
                    {
                        // Defer select-all until item is active
                        ImGui::setItemDefaultFocus();
                    }
                }
                ImGui::beginDisabled(!modelsReady);
                const char* hintText = modelsReady ? "Ask anything" : "";

                // Show pending attachments ABOVE the input field
                if (!s.pendingImagePaths.isEmpty())
                {
                    ImGui::dummy(ImVec2(0, 4));
                    float const thumbSize = 48.0f;
                    float const spacing = 6.0f;
                    int idxToRemove = -1;

                    for (int ai = 0; ai < (int)s.pendingImagePaths.getCount(); ++ai)
                    {
                        if (ai > 0)
                            ImGui::sameLine(0.0f, spacing);
                        ImGui::pushID(ai);
                        ImVec2 start = ImGui::GetCursorScreenPos();
                        ImVec2 end = ImVec2(start.x + thumbSize, start.y + thumbSize);
                        ImDrawList* dl = ImGui::GetWindowDrawList();
                        dl->AddRectFilled(start, end, ImGui::getColorU32(ImGui::Color::FrameBg), 6.0f);
                        dl->AddRect(start, end, ImGui::getColorU32(ImGui::Color::Border), 6.0f);
                        if (imageCache)
                        {
                            if (CachedImage const* imageBuffer = imageCache->getImage(s.pendingImagePaths[ai]))
                            {
                                if (imageBuffer->textureId != 0)
                                {
                                    dl->AddImage((void*)(intptr_t)imageBuffer->textureId, start, end);
                                }
                            }
                        }
                        // Interactive remove control using Codicon::X overlay
                        ImVec2 btnMin(end.x - 18.0f, start.y);
                        ImVec2 btnMax(end.x, start.y + 18.0f);
                        ImGui::setCursorScreenPos(btnMin);
                        ImGui::invisibleButton("remove", ImVec2(btnMax.x - btnMin.x, btnMax.y - btnMin.y));
                        bool hovered = ImGui::isItemHovered();
                        if (ImGui::isItemClicked())
                            idxToRemove = ai;
                        String icon = String(UI::Codicon::X);
                        ImU32 col = ImGui::getColorU32(hovered ? ImGui::Color::Text : ImGui::Color::TextDisabled);
                        ImVec2 textSize = ImGui::measureText(icon);
                        ImVec2 iconPos(btnMax.x - textSize.x - 2.0f, btnMin.y + 1.0f);
                        dl->AddText(iconPos, col, icon.asPointer());
                        ImGui::setCursorScreenPos(ImVec2(end.x, end.y));
                        ImGui::popID();
                    }

                    if (idxToRemove >= 0 && idxToRemove < (int)s.pendingImagePaths.getCount())
                    {
                        s.pendingImagePaths.removeRange(s.pendingImagePaths.begin() + idxToRemove, s.pendingImagePaths.begin() + idxToRemove + 1);
                    }
                    ImGui::dummy(ImVec2(0, 6));
                }

                bool submitted = ImGui::inputTextWithHint("##chat-input", hintText, s.input, flags);

                // If we requested select-all, perform it once input is active
                if (s.selectAllPromptRequested && ImGui::isItemActive())
                {
                    ImGuiInputTextState* state = ImGui::GetInputTextState(ImGui::getID("##chat-input"));

                    if (state)
                    {
                        state->SelectAll();
                        s.selectAllPromptRequested = false;
                    }
                }
                // Cancel edit when input loses focus without submit
                if (s.editingIndex >= 0 && ImGui::isItemDeactivated() && !submitted)
                {
                    s.editingIndex = -1;
                    s.selectAllPromptRequested = false;
                    s.input.removeAll();
                }
                ImGui::endDisabled();

                // (moved preview above input)

                // Handle Enter key submission
                if (submitted)
                {
                    if (canSend)
                    {
                        // Process submission when conditions are met
                        String prompt = StringUtilities::trimmed(s.input);

                        if (s.editingIndex >= 0 && s.editingIndex < (int)s.history.getCount())
                        {
                            s.history[s.editingIndex].text = prompt;
                            int edited = s.editingIndex;
                            s.editingIndex = -1;
                            resendAfterEdit(i, edited);
                        }
                        else
                        {
                            sendMessageForSession(i, prompt);
                            // Ask provider to persist default model
                            if (llmProvider)
                            {
                                llmProvider->setDefaultModel(model);
                            }
                        }

                        s.input.removeAll();
                        s.focusPromptRequested = true;
                    }
                    else
                    {
                        // Re-focus input when submission blocked to maintain user flow
                        s.focusPromptRequested = true;
                    }
                }

                // Model combo and send button row
                ImGui::PushItemWidth(260.0f);
                // Provider icon left of model combo
                String currentProvider = sessionManager.hasValidActiveSession() ? sessionManager.getActiveSession().providerType : ([&]()
                                                                                                                                    {
                                                                                                                                        if (auto* ss = MOSAIC_SERVICE(SettingsService))
                                                                                                                                            return ss->get<String>("Mosaic.AI.Chat/llmProvider");
                                                                                                                                        return String();
                                                                                                                                    })();
                if (!currentProvider.isEmpty())
                {
                    TypeId providerTypeId = TypeRegistry::get().getTypeIdFromName(currentProvider);

                    if (auto* extService = MOSAIC_SERVICE(ExtensionService))
                    {
                        if (providerTypeId.isValid())
                        {
                            if (ExtensionInfo* info = extService->getExtensionForType(providerTypeId))
                            {
                                // Compute target size to align with combo height
                                float const frameH = ImGui::GetFrameHeight();
                                float const iconSize = std::max(12.0f, frameH - 2.0f);

                                // Prefer image icon if available
                                bool drewIcon = false;
                                if (!info->iconPath.isEmpty() && imageCache)
                                {
                                    if (CachedImage const* imageBuffer = imageCache->getImage(info->iconPath))
                                    {
                                        if (imageBuffer->textureId != 0)
                                        {
                                            float const yBase = ImGui::GetCursorPosY();
                                            ImGui::SetCursorPosY(yBase + (frameH - iconSize) * 0.5f);
                                            ImGui::Image((void*)(intptr_t)imageBuffer->textureId, ImVec2(iconSize, iconSize));
                                            // Restore baseline for subsequent widgets on this row
                                            ImGui::SetCursorPosY(yBase);
                                            drewIcon = true;
                                        }
                                    }
                                }
                                if (!drewIcon)
                                {
                                    // Emoji/icon fallback aligned to frame padding
                                    ImGui::alignTextToFramePadding();
                                    String iconText = info->iconEmoji.isEmpty() ? String("🧩") : info->iconEmoji;
                                    ImGui::text(iconText);
                                }
                                if (ImGui::isItemHovered())
                                {
                                    String tip = info->title.isEmpty() ? info->name : info->title;
                                    ImGui::setTooltip(tip);
                                }
                                ImGui::sameLine(0.0f, ImGui::getStyle().ItemInnerSpacing.x);
                            }
                        }
                    }
                }

                String comboLabel = (availableModels.isEmpty() ? String("(no models)") : model);
                {
                    String low = comboLabel;

                    for (auto& c : low)
                        c = (char)tolower(c);
                    bool imageOnly = (low.findFirst("gpt-image") != String::InvalidIndex);
                    bool vision = (low.findFirst("gpt-5") != String::InvalidIndex) || (low.findFirst("gpt-4o") != String::InvalidIndex) || (low.findFirst("4.1") != String::InvalidIndex) || (low.findFirst("omni") != String::InvalidIndex) || (low.findFirst("o3") != String::InvalidIndex);

                    if (imageOnly)
                        comboLabel += " (image)";
                    else if (vision)
                        comboLabel += " (vision)";
                }
                bool openCombo = ImGui::beginCombo("🧠 Model", comboLabel.asPointer());
                if (openCombo)
                {
                    if (modelsLoading)
                    {
                        ImGui::selectable("Loading…", false, ImGui::SelectableFlags::Disabled);
                    }
                    else if (!modelsError.isEmpty())
                    {
                        ImGui::selectable(modelsError, false, ImGui::SelectableFlags::Disabled);
                    }
                    else
                    {
                        for (auto const& m : availableModels)
                        {
                            bool selected = (m.id == model);
                            String displayText = m.id;

                            // Build display text with capability icons
                            String capabilityIcons;

                            // Text capability
                            if (hasCapability(m.capabilities, LlmCapability::Text))
                            {
                                auto capIcon = getCapabilityIcon(LlmCapability::Text);
                                capabilityIcons += String(capIcon.icon) + " ";
                            }

                            // Vision capability
                            if (hasCapability(m.capabilities, LlmCapability::Vision))
                            {
                                auto capIcon = getCapabilityIcon(LlmCapability::Vision);
                                capabilityIcons += String(capIcon.icon) + " ";
                            }

                            // Function calling capability
                            if (hasCapability(m.capabilities, LlmCapability::FunctionCalling))
                            {
                                auto capIcon = getCapabilityIcon(LlmCapability::FunctionCalling);
                                capabilityIcons += String(capIcon.icon) + " ";
                            }

                            // Image generation capability
                            if (hasCapability(m.capabilities, LlmCapability::ImageGeneration))
                            {
                                auto capIcon = getCapabilityIcon(LlmCapability::ImageGeneration);
                                capabilityIcons += String(capIcon.icon) + " ";
                            }

                            // Speech to text capability
                            if (hasCapability(m.capabilities, LlmCapability::SpeechToText))
                            {
                                auto capIcon = getCapabilityIcon(LlmCapability::SpeechToText);
                                capabilityIcons += String(capIcon.icon) + " ";
                            }

                            // Text to speech capability
                            if (hasCapability(m.capabilities, LlmCapability::TextToSpeech))
                            {
                                auto capIcon = getCapabilityIcon(LlmCapability::TextToSpeech);
                                capabilityIcons += String(capIcon.icon) + " ";
                            }

                            // Embedding capability
                            if (hasCapability(m.capabilities, LlmCapability::Embedding))
                            {
                                auto capIcon = getCapabilityIcon(LlmCapability::Embedding);
                                capabilityIcons += String(capIcon.icon) + " ";
                            }

                            // Moderation capability
                            if (hasCapability(m.capabilities, LlmCapability::Moderation))
                            {
                                auto capIcon = getCapabilityIcon(LlmCapability::Moderation);
                                capabilityIcons += String(capIcon.icon) + " ";
                            }

                            // Combine model name with capability icons
                            if (!capabilityIcons.isEmpty())
                            {
                                displayText += " " + capabilityIcons;
                            }

                            if (ImGui::selectable(displayText, selected))
                            {
                                model = m.id;
                                if (llmProvider)
                                {
                                    llmProvider->setDefaultModel(model);
                                }

                                // Set default operation based on model capabilities
                                if (sessionManager.hasValidActiveSession())
                                {
                                    ChatSession& sref = sessionManager.getActiveSession();
                                    auto availableOperations = getOperationsForCapability(m.capabilities);

                                    // Set default operation based on model type
                                    if (hasCapability(m.capabilities, LlmCapability::ImageGeneration))
                                    {
                                        sref.selectedOperation = LlmOperation::Generate;
                                    }
                                    else if (hasCapability(m.capabilities, LlmCapability::Text))
                                    {
                                        sref.selectedOperation = LlmOperation::Chat;
                                    }
                                    else if (hasCapability(m.capabilities, LlmCapability::SpeechToText))
                                    {
                                        sref.selectedOperation = LlmOperation::Transcribe;
                                    }
                                    else if (hasCapability(m.capabilities, LlmCapability::TextToSpeech))
                                    {
                                        sref.selectedOperation = LlmOperation::Synthesize;
                                    }
                                    else if (hasCapability(m.capabilities, LlmCapability::Embedding))
                                    {
                                        sref.selectedOperation = LlmOperation::Embed;
                                    }
                                    else if (!availableOperations.isEmpty())
                                    {
                                        sref.selectedOperation = availableOperations[0];
                                    }
                                }
                            }

                            if (selected)
                            {
                                ImGui::setItemDefaultFocus();
                            }

                            // Show tooltip with detailed capability and operation information on hover
                            if (ImGui::isItemHovered())
                            {
                                String tooltip = String(m.name) + "\n\nCapabilities:";

                                if (hasCapability(m.capabilities, LlmCapability::Text))
                                {
                                    auto capIcon = getCapabilityIcon(LlmCapability::Text);
                                    tooltip += "\n" + String(capIcon.icon) + " " + capIcon.tooltip;
                                }

                                if (hasCapability(m.capabilities, LlmCapability::Vision))
                                {
                                    auto capIcon = getCapabilityIcon(LlmCapability::Vision);
                                    tooltip += "\n" + String(capIcon.icon) + " " + capIcon.tooltip;
                                }

                                if (hasCapability(m.capabilities, LlmCapability::FunctionCalling))
                                {
                                    auto capIcon = getCapabilityIcon(LlmCapability::FunctionCalling);
                                    tooltip += "\n" + String(capIcon.icon) + " " + capIcon.tooltip;
                                }

                                if (hasCapability(m.capabilities, LlmCapability::ImageGeneration))
                                {
                                    auto capIcon = getCapabilityIcon(LlmCapability::ImageGeneration);
                                    tooltip += "\n" + String(capIcon.icon) + " " + capIcon.tooltip;
                                }

                                if (hasCapability(m.capabilities, LlmCapability::SpeechToText))
                                {
                                    auto capIcon = getCapabilityIcon(LlmCapability::SpeechToText);
                                    tooltip += "\n" + String(capIcon.icon) + " " + capIcon.tooltip;
                                }

                                if (hasCapability(m.capabilities, LlmCapability::TextToSpeech))
                                {
                                    auto capIcon = getCapabilityIcon(LlmCapability::TextToSpeech);
                                    tooltip += "\n" + String(capIcon.icon) + " " + capIcon.tooltip;
                                }

                                if (hasCapability(m.capabilities, LlmCapability::Embedding))
                                {
                                    auto capIcon = getCapabilityIcon(LlmCapability::Embedding);
                                    tooltip += "\n" + String(capIcon.icon) + " " + capIcon.tooltip;
                                }

                                if (hasCapability(m.capabilities, LlmCapability::Moderation))
                                {
                                    auto capIcon = getCapabilityIcon(LlmCapability::Moderation);
                                    tooltip += "\n" + String(capIcon.icon) + " " + capIcon.tooltip;
                                }

                                // Add available operations
                                auto availableOperations = getOperationsForCapability(m.capabilities);
                                if (!availableOperations.isEmpty())
                                {
                                    tooltip += "\n\nOperations:";
                                    for (const auto& operation : availableOperations)
                                    {
                                        auto opInfo = getOperationDisplayInfo(operation);
                                        tooltip += "\n" + String(opInfo.icon) + " " + opInfo.name;
                                    }
                                }

                                if (!m.description.isEmpty())
                                {
                                    tooltip += "\n\n" + m.description;
                                }

                                ImGui::setTooltip(tooltip);
                            }
                        }
                    }

                    ImGui::endCombo();
                }
                ImGui::PopItemWidth();

                // Show operation selector for models that support multiple operations
                if (sessionManager.hasValidActiveSession() && llmProvider && !availableModels.isEmpty())
                {
                    // Get current model's capabilities from cached models
                    auto currentModelIt = std::find_if(availableModels.begin(), availableModels.end(), [this](const LlmModel& m)
                                                       {
                                                           return m.id == model;
                                                       });

                    if (currentModelIt != availableModels.end())
                    {
                        LlmCapability modelCapabilities = currentModelIt->capabilities;
                        auto availableOperations = getOperationsForCapability(modelCapabilities);

                        // Only show operation selector if there are multiple operations available
                        if (availableOperations.getCount() > 1)
                        {
                            ImGui::sameLine(0.0f, ImGui::getStyle().ItemInnerSpacing.x);
                            ChatSession& sref = sessionManager.getActiveSession();

                            // Find current operation's display info
                            auto currentOpInfo = getOperationDisplayInfo(sref.selectedOperation);

                            ImGui::setNextItemWidth(140.0f);

                            if (ImGui::beginCombo("Op", currentOpInfo.name))
                            {
                                for (const auto& operation : availableOperations)
                                {
                                    auto opInfo = getOperationDisplayInfo(operation);
                                    bool selected = (sref.selectedOperation == operation);

                                    // Create display text with icon
                                    String displayText = String(opInfo.icon) + " " + opInfo.name;

                                    if (ImGui::selectable(displayText, selected))
                                    {
                                        sref.selectedOperation = operation;
                                    }

                                    if (selected)
                                    {
                                        ImGui::setItemDefaultFocus();
                                    }

                                    // Show tooltip on hover
                                    if (ImGui::isItemHovered())
                                    {
                                        ImGui::setTooltip(opInfo.description);
                                    }
                                }
                                ImGui::endCombo();
                            }
                        }
                    }
                }

                // Attach image button + send button on same line, aligned to right
                ImGui::sameLine();
                float const attachButtonWidth = 40.0f;
                float const sendButtonWidth = 40.0f;
                float const availWidth = ImGui::getContentSize().x;
                float const totalButtonsWidth = attachButtonWidth + 4.0f + sendButtonWidth;
                if (availWidth > totalButtonsWidth)
                {
                    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + availWidth - totalButtonsWidth);
                }

                // Attachment (image) picker button
                {
                    ImGui::beginDisabled(!modelsReady);

                    if (ImGui::button("🖼️##attach-image", ImVec2(attachButtonWidth, 0)))
                    {
                        if (SystemService* systemService = MOSAIC_SERVICE(SystemService))
                        {
                            String const imagePath = systemService->showOpenFileDialog("Select Image", "");

                            if (!imagePath.isEmpty())
                            {
                                s.pendingImagePaths.append(imagePath);
                                if (imageCache)
                                {
                                    imageCache->preloadImage(imagePath);
                                }
                            }
                        }
                    }
                    ImGui::endDisabled();
                }

                ImGui::sameLine();

                if (s.sending || s.cancelling)
                {
                    // Show stop button when sending or cancelling
                    ImGui::beginDisabled(s.cancelling);

                    if (ImGui::button("⏹️##stop-button", ImVec2(sendButtonWidth, 0)))
                    {
                        if (!s.cancelling)
                        {
                            s.cancelRequested = true;
                            s.cancelling = true; // Enter cancelling state
                        }
                    }
                    ImGui::endDisabled();
                }
                else
                {
                    // Show send button when not sending
                    ImGui::beginDisabled(!canSend);

                    if (ImGui::button("⬆️##send-button", ImVec2(sendButtonWidth, 0)))
                    {
                        if (canSend)
                        {
                            String prompt = StringUtilities::trimmed(s.input);

                            if (s.editingIndex >= 0 && s.editingIndex < (int)s.history.getCount())
                            {
                                s.history[s.editingIndex].text = prompt;
                                int edited = s.editingIndex;
                                s.editingIndex = -1;
                                resendAfterEdit(i, edited);
                            }
                            else
                            {
                                sendMessageForSession(i, prompt);
                                if (llmProvider)
                                {
                                    llmProvider->setDefaultModel(model);
                                }
                            }

                            s.input.removeAll();
                            s.focusPromptRequested = true;
                        }
                    }
                    ImGui::endDisabled();
                }

                if (ImGui::isItemHovered())
                {
                    if (s.cancelling)
                    {
                        ImGui::setTooltip("Cancelling request...");
                    }
                    else if (s.sending)
                    {
                        ImGui::setTooltip("Cancel current request");
                    }
                    else if (!canSend)
                    {
                        if (!modelsReady)
                        {
                            ImGui::setTooltip("Loading models...");
                        }
                        else if (StringUtilities::trimmed(s.input).isEmpty())
                        {
                            ImGui::setTooltip("Enter a message to send");
                        }
                    }
                }
            }
            ImGui::end();

            if (!open)
            {
                sessionManager.closeSession(i);
                autoSaveSessions();
                ++i;
                currentlyRenderingSessionIndex = -1;
                continue;
            }

            ++i;
            currentlyRenderingSessionIndex = -1;
        }

        // Apply deferred tab operations now that rendering loop is complete
        if (pendingCloseOthers >= 0 && pendingCloseOthers < sessionManager.getSessionCount())
        {
            sessionManager.setActiveSession(pendingCloseOthers);
            closeOtherSessions();
        }
        else if (pendingCloseTab >= 0 && pendingCloseTab < sessionManager.getSessionCount())
        {
            sessionManager.setActiveSession(pendingCloseTab);
            closeActiveSession();
        }

        if (showApiInspectorPanel)
        {
            // Always render inspector window; if no valid session, show a placeholder
            ImGui::setNextWindowDockID(rightDockId != 0 ? rightDockId : innerDockspaceId, ImGui::Cond::Appearing);
            ImGui::setNextWindowClass(&windowClass);
            if (ImGui::begin("🧪 API Inspector###AIChatApiInspector", &showApiInspectorPanel))
            {
                if (sessionManager.hasValidActiveSession())
                {
                    ChatSession& s = sessionManager.getActiveSession();
                    renderApiInspectorForSession(s, sessionManager.getActiveSessionIndex());
                }
                else
                {
                    ImGui::text("No chat selected.");
                }
            }
            ImGui::end();
        }

        if (showInstructionsPanel)
        {
            ImGui::setNextWindowDockID(rightDockId != 0 ? rightDockId : innerDockspaceId, ImGui::Cond::Appearing);
            ImGui::setNextWindowClass(&windowClass);
            if (ImGui::begin("📝 Instructions###AIChatInstructions", &showInstructionsPanel))
            {
                renderInstructionsPanel();
            }
            ImGui::end();
        }

        if (showHistoryPanel)
        {
            ImGui::setNextWindowDockID(rightDockId != 0 ? rightDockId : innerDockspaceId, ImGui::Cond::Appearing);
            ImGui::setNextWindowClass(&windowClass);
            if (ImGui::begin("🕘 History###AIChatHistory", &showHistoryPanel))
            {
                renderHistoryPanel();
            }
            ImGui::end();
        }
    }

    void ChatView::renderTabBar()
    {
        ImGui::TabBarFlags tabFlags = ImGui::TabBarFlags::Reorderable | ImGui::TabBarFlags::FittingPolicyScroll;

        if (ImGui::beginTabBar("AIChatTabs", tabFlags))
        {
            for (int i = 0; i < sessionManager.getSessionCount(); ++i)
            {
                ImGui::pushID(i);

                ChatSession const& session = sessionManager.getSession(i);
                String const& label = session.title.isEmpty() ? String("New Chat") : session.title;
                bool const open = true;
                if (ImGui::beginTabItem(label.asPointer()))
                {
                    sessionManager.setActiveSession(i);
                    // Context menu on right-click over the tab item
                    if (ImGui::beginPopupContextItem("TabContext"))
                    {
                        if (ImGui::menuItem((String(UI::Codicon::X) + " Close Tab")))
                        {
                            closeActiveSession();
                        }

                        if (ImGui::menuItem((String(UI::Codicon::CloseAll) + " Close Others"), nullptr, false, sessionManager.getSessionCount() > 1))
                        {
                            closeOtherSessions();
                        }

                        ImGui::separator();

                        if (ImGui::menuItem((String(UI::Codicon::Edit) + " Rename...")))
                        {
                            if (windowService)
                            {
                                ChatSession const& session = sessionManager.getSession(i);
                                UI::InputBoxOptions options;
                                options.title = "Rename Chat";
                                options.value = session.title.isEmpty() ? String("New Chat") : session.title;
                                options.modal = true;

                                int sessionIndex = i;
                                auto thenable = windowService->showInputBox(options);
                                thenable->onResolve([this, sessionIndex](String const& newName)
                                                    {
                                                        if (!newName.isEmpty() && sessionIndex >= 0 && sessionIndex < sessionManager.getSessionCount())
                                                        {
                                                            sessionManager.renameSession(sessionIndex, newName);
                                                            autoSaveSessions();
                                                        }
                                                    });
                            }
                        }
                        ImGui::endPopup();
                    }

                    // (inline rename overlay removed)

                    ImGui::endTabItem();
                }
                ImGui::popID();
            }

            // Trailing '+' to add a new chat
            if (ImGui::tabItemButton("+", ImGui::TabItemFlags::Trailing))
            {
                newSession();
            }
            ImGui::sameLine(0.0f, ImGui::getStyle().ItemInnerSpacing.x);
            ImGui::tabItemButton("…", ImGui::TabItemFlags::Trailing);
            if (ImGui::isItemActivated())
            {
                ImGui::openPopup("ChatGlobalMenu");
            }

            if (ImGui::beginPopup("ChatGlobalMenu"))
            {
                if (ImGui::menuItem("Close Chat", nullptr, false, sessionManager.getSessionCount() > 0))
                    closeActiveSession();
                if (ImGui::menuItem("Close Other Chats", nullptr, false, sessionManager.getSessionCount() > 1))
                    closeOtherSessions();
                ImGui::separator();
                if (ImGui::menuItem("Chat Settings"))
                    openChatSettings();
                ImGui::endPopup();
            }

            ImGui::endTabBar();
        }
    }

    void ChatView::newSession()
    {
        int newIndex = sessionManager.createNewSession("New Chat");
        sessionManager.setActiveSession(newIndex);
        // Associate session with current provider selection
        sessionManager.getActiveSession().providerType = ([&]()
                                                          {
                                                              if (auto* ss = MOSAIC_SERVICE(SettingsService))
                                                                  return ss->get<String>("Mosaic.AI.Chat/llmProvider");
                                                              return String();
                                                          })();
        sessionManager.getActiveSession().input.removeAll();
        autoSaveSessions();
        sessionManager.getActiveSession().scrollToEnd = true;
        sessionManager.getActiveSession().focusPromptRequested = true;
    }

    void ChatView::closeActiveSession()
    {
        if (sessionManager.hasValidActiveSession())
        {
            sessionManager.closeSession(sessionManager.getActiveSessionIndex());
            autoSaveSessions();
        }
    }

    void ChatView::closeOtherSessions()
    {
        if (!sessionManager.hasValidActiveSession())
            return;

        sessionManager.closeAllOtherSessions();
        autoSaveSessions();
    }

    void ChatView::openChatSettings()
    {
        UI::ViewService* viewService = MOSAIC_SERVICE(UI::ViewService);
        if (viewService)
        {
            viewService->openViewWith("tool.settings", String("Mosaic.AI.Chat.backend"));
        }
    }

    void ChatView::openSelectedProviderSettings()
    {
        ExtensionService* extensionService = MOSAIC_SERVICE(ExtensionService);
        UI::ViewService* viewService = MOSAIC_SERVICE(UI::ViewService);
        if (extensionService == nullptr || viewService == nullptr)
        {
            return;
        }

        String selectedLlmProvider = [&]()
        {
            if (auto* ss = MOSAIC_SERVICE(SettingsService))
                return ss->get<String>("Mosaic.AI.Chat/llmProvider");
            return String();
        }();
        TypeId selectedLlmProviderId = TypeRegistry::get().getTypeIdFromName(selectedLlmProvider);
        if (!selectedLlmProviderId.isValid())
        {
            openChatSettings();
            return;
        }

        auto moduleOpt = extensionService->getModuleForType(selectedLlmProviderId);
        if (!moduleOpt.hasValue())
        {
            openChatSettings();
            return;
        }

        // Map module name to owning extension by scanning available extensions and their modules
        String const moduleName = moduleOpt.getValue();
        Vector<ExtensionInfo> allExtensions = extensionService->getAvailableExtensions();
        String targetExtensionName;
        for (auto const& ext : allExtensions)
        {
            for (auto const& mod : ext.modules)
            {
                if (mod.name == moduleName)
                {
                    targetExtensionName = ext.name;
                    break;
                }
            }

            if (!targetExtensionName.isEmpty())
                break;
        }

        if (targetExtensionName.isEmpty())
        {
            openChatSettings();
            return;
        }

        // Open settings focused on this extension (SettingsView resolves to the first category)
        viewService->openViewWith("tool.settings", targetExtensionName);
    }

    void ChatView::renderMessageBubble(Message const& m, float availWidth, int messageIndex)
    {
        ImGuiStyle const& style = ImGui::getStyle();
        float const maxBubble = std::min(availWidth, std::min(600.0f, std::max(240.0f, availWidth * 0.85f)));
        String const label = m.text;

        // Choose alignment and colors
        bool const isUser = (m.role == "user");
        ImVec4 bg = isUser ? colorUserBg : colorAssistantBg;
        ImVec4 border = isUser ? colorUserBorder : colorAssistantBorder;
        ImVec4 textCol = isUser ? colorUserText : colorAssistantText;

        // Highlight bubble if currently being edited
        if (currentlyRenderingSessionIndex >= 0 && currentlyRenderingSessionIndex < sessionManager.getSessionCount())
        {
            ChatSession const& sess = sessionManager.getSession(currentlyRenderingSessionIndex);
            if (sess.editingIndex == messageIndex)
            {
                bg.w = 0.9f * bg.w;
                border = ImVec4(0.3f, 0.6f, 1.0f, 1.0f);
            }
        }

        // Compute inner target size considering images and text
        float const maxInnerWidth = std::max(1.0f, maxBubble - bubblePadding * 2.0f);
        bool const hasImages = isUser && !m.imageFilePaths.isEmpty();

        // Text metrics
        ImVec2 const textSizeNoWrap = label.isEmpty() ? ImVec2(0, 0) : ImGui::measureText(label, true, 0.0f);
        ImVec2 const textSizeWrapped = label.isEmpty() ? ImVec2(0, 0) : ImGui::measureText(label, true, maxInnerWidth);
        bool wrapped = (!label.isEmpty() && textSizeNoWrap.x > maxInnerWidth);

        // Image block metrics (vertical list, preserve aspect ratio per image)
        float imageBlockW = 0.0f;
        float imageBlockH = 0.0f;
        Vector<ImVec2> imageSizes;
        if (hasImages)
        {
            imageSizes.reserve(m.imageFilePaths.getCount());

            for (auto const& path : m.imageFilePaths)
            {
                float iw = maxInnerWidth;
                float ih = iw * 0.75f; // default fallback if we don't know
                if (imageCache)
                {
                    if (CachedImage const* imageBuffer = imageCache->getImage(path))
                    {
                        if (imageBuffer->textureId != 0 && imageBuffer->width > 0 && imageBuffer->height > 0)
                        {
                            float aspect = static_cast<float>(imageBuffer->height) / static_cast<float>(imageBuffer->width);
                            iw = std::min(maxInnerWidth, static_cast<float>(imageBuffer->width));
                            ih = iw * aspect;
                        }
                    }
                }
                imageSizes.appendMake(ImVec2(iw, ih));
                imageBlockW = std::max(imageBlockW, iw);
                imageBlockH += ih;
            }

            if (imageSizes.getCount() > 1)
                imageBlockH += 4.0f * static_cast<float>(imageSizes.getCount() - 1);
        }

        float innerW = std::max(imageBlockW, std::min(textSizeNoWrap.x, maxInnerWidth));
        float innerH = imageBlockH + (label.isEmpty() ? 0.0f : (textSizeWrapped.y + (hasImages ? 4.0f : 0.0f)));

        // If no content at all, don't render a bubble
        if (innerW <= 0.0f && innerH <= 0.0f)
        {
            return;
        }
        ImVec2 innerSize(innerW, innerH);
        // Ensure minimum size to avoid rounding/text overlap and honor style.FramePadding
        float minW = ImGui::GetTextLineHeight() + bubblePadding * 2.0f; // at least a circle-ish width
        float minH = ImGui::GetTextLineHeight() + bubblePadding * 2.0f;
        ImVec2 const bubbleSize(std::max(innerSize.x + bubblePadding * 2.0f, minW),
                                std::max(innerSize.y + bubblePadding * 2.0f, minH));

        // Horizontal alignment: user right, assistant left
        float const fullW = ImGui::getContentSize().x;
        float const cursorX = isUser ? (ImGui::GetCursorPosX() + fullW - bubbleSize.x) : ImGui::GetCursorPosX();
        ImGui::SetCursorPosX(cursorX);

        // Bubble rect
        ImVec2 const pMin = ImGui::GetCursorScreenPos();
        ImVec2 const pMax(pMin.x + bubbleSize.x, pMin.y + bubbleSize.y);
        ImVec2 const pMinLocal = ImGui::GetCursorPos();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(pMin, pMax, ImGui::ColorConvertFloat4ToU32(bg), bubbleRounding);
        dl->AddRect(pMin, pMax, ImGui::ColorConvertFloat4ToU32(border), bubbleRounding);

        // Content inside bubble: optional images (user) then text
        ImVec2 const contentPosLocal(pMinLocal.x + bubblePadding, pMinLocal.y + bubblePadding);
        ImGui::SetCursorPos(contentPosLocal);
        if (hasImages)
        {
            for (size_t ii = 0; ii < m.imageFilePaths.getCount(); ++ii)
            {
                ImVec2 startLocal = ImGui::GetCursorPos();
                ImVec2 size = (ii < imageSizes.getCount() ? imageSizes[ii] : ImVec2(std::min(maxInnerWidth, 200.0f), std::min(maxInnerWidth, 200.0f) * 0.75f));
                ImVec2 start = ImGui::GetCursorScreenPos();
                ImVec2 end = ImVec2(start.x + size.x, start.y + size.y);
                ImDrawList* dl2 = ImGui::GetWindowDrawList();
                dl2->AddRectFilled(start, end, ImGui::getColorU32(ImGui::Color::FrameBg), 6.0f);
                dl2->AddRect(start, end, ImGui::getColorU32(ImGui::Color::Border), 6.0f);
                if (imageCache)
                {
                    if (CachedImage const* imageBuffer = imageCache->getImage(m.imageFilePaths[ii]))
                    {
                        if (imageBuffer->textureId != 0)
                        {
                            dl2->AddImage((void*)(intptr_t)imageBuffer->textureId, start, end, ImVec2(0, 0), ImVec2(1, 1));
                        }
                    }
                }
                float nextYLocal = startLocal.y + size.y + ((ii + 1 < m.imageFilePaths.getCount()) ? 4.0f : 0.0f);
                ImGui::SetCursorPos(ImVec2(startLocal.x, nextYLocal));
            }
        }

        if (!label.isEmpty())
        {
            float const textStartYLocal = contentPosLocal.y + imageBlockH + (hasImages ? 4.0f : 0.0f);
            ImGui::SetCursorPos(ImVec2(contentPosLocal.x, textStartYLocal));
            if (wrapped)
                ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + maxInnerWidth);
            ImGui::pushStyleColor(ImGui::Color::Text, textCol);
            ImGui::text(label);
            ImGui::popStyleColor();
            if (wrapped)
                ImGui::PopTextWrapPos();
        }

        // Check if speech has ended and reset speaking state
        if (currentlySpeakingMessageIndex == messageIndex && !isSpeaking())
        {
            currentlySpeakingMessageIndex = -1;
        }

        // Advance cursor to below bubble
        ImGui::SetCursorPos(ImVec2(pMinLocal.x, pMinLocal.y + bubbleSize.y));

        // Hot toolbar under the bubble (always reserve space, only show buttons on hover)
        float const toolbarHeight = 28.0f;
        float const buttonSize = 24.0f;
        float const buttonSpacing = 4.0f;

        // Extend hover area to include the toolbar space so user can reach the buttons
        ImVec2 const hoverAreaMin = pMin;
        ImVec2 const hoverAreaMax = ImVec2(pMax.x, pMax.y + toolbarHeight + 2.0f);
        bool const showHotToolbar = ImGui::isMouseHoveringRect(hoverAreaMin, hoverAreaMax);

        if (showHotToolbar)
        {
            // Position toolbar: bottom-left for assistant, bottom-right for user
            float toolbarWidth = 0.0f;
            if (isUser)
            {
                // User: copy + edit buttons
                toolbarWidth = 2 * buttonSize + buttonSpacing;
            }
            else
            {
                // Assistant: copy + speak buttons (if TTS available)
                bool hasTTS = getTTSProvider();
                toolbarWidth = hasTTS ? (2 * buttonSize + buttonSpacing) : buttonSize;
            }

            float toolbarX = isUser ? (pMax.x - toolbarWidth) : pMin.x;
            ImVec2 toolbarPos(toolbarX, pMax.y + 2.0f);

            ImGui::setCursorScreenPos(toolbarPos);

            // button styling
            ImGui::pushStyleColor(ImGui::Color::Button, ImVec4(0.15f, 0.15f, 0.15f, 0.7f));
            ImGui::pushStyleColor(ImGui::Color::ButtonHovered, ImVec4(0.25f, 0.25f, 0.25f, 0.8f));
            ImGui::pushStyleColor(ImGui::Color::ButtonActive, ImVec4(0.35f, 0.35f, 0.35f, 0.9f));
            ImGui::pushStyleVar(ImGui::StyleVar::FrameRounding, 4.0f);
            ImGui::pushStyleVar(ImGui::StyleVar::ItemSpacing, ImVec2(buttonSpacing, 0));

            // Copy button (always available)
            String copyId = String("📋##copy_") + StringUtilities::toString(messageIndex);
            if (ImGui::button(copyId, ImVec2(buttonSize, buttonSize)))
            {
                MOSAIC_WITH_SERVICE(SystemService, {
                    service->copyToClipboard(String(label));
                });
            }

            if (ImGui::isItemHovered())
            {
                ImGui::setTooltip("Copy message");
            }

            if (isUser)
            {
                // User messages: Edit button
                ImGui::sameLine();
                String editId = String("✏##edit_") + StringUtilities::toString(messageIndex);
                if (ImGui::button(editId, ImVec2(buttonSize, buttonSize)))
                {
                    if (currentlyRenderingSessionIndex >= 0 && currentlyRenderingSessionIndex < sessionManager.getSessionCount())
                    {
                        ChatSession& s = sessionManager.getSession(currentlyRenderingSessionIndex);
                        s.input = label;                   // move text to prompt
                        s.focusPromptRequested = true;     // focus prompt on next frame
                        s.selectAllPromptRequested = true; // ensure select-all even if same text
                        s.editingIndex = messageIndex;     // mark message being edited
                    }
                }
                if (ImGui::isItemHovered())
                {
                    ImGui::setTooltip("Edit message");
                }
            }
            else
            {
                // Assistant messages: Speak/Stop button (if TTS available)
                if (getTTSProvider())
                {
                    ImGui::sameLine();
                    bool thisMessageSpeaking = isMessageSpeaking(messageIndex);
                    String buttonIcon = thisMessageSpeaking ? "⏹" : "🔊";
                    String buttonId = buttonIcon + "##speak_" + StringUtilities::toString(messageIndex);
                    String tooltipText = thisMessageSpeaking ? "Stop speaking" : "Speak message";

                    if (ImGui::button(buttonId, ImVec2(buttonSize, buttonSize)))
                    {
                        if (thisMessageSpeaking)
                        {
                            stopSpeaking();
                        }
                        else
                        {
                            speakText(label, messageIndex);
                        }
                    }

                    if (ImGui::isItemHovered())
                    {
                        ImGui::setTooltip(tooltipText);
                    }
                }
            }

            ImGui::popStyleVar(2);
            ImGui::popStyleColor(3);
        }

        // Context menu on the bubble
        String ctxId = String("BubbleMenu-") + StringUtilities::toString(messageIndex);
        if (ImGui::isMouseClicked(ImGui::MouseButton::Right) && ImGui::isWindowHovered() && ImGui::isMouseHoveringRect(pMin, pMax))
        {
            ImGui::openPopup(ctxId);
        }

        if (ImGui::beginPopup(ctxId.asPointer()))
        {
            if (ImGui::menuItem("📋 Copy"))
            {
                MOSAIC_WITH_SERVICE(SystemService, {
                    service->copyToClipboard(String(label));
                });
            }

            // Speak option for assistant messages
            if (!isUser && getTTSProvider())
            {
                bool thisMessageSpeaking = isMessageSpeaking(messageIndex);
                String speakMenuText = thisMessageSpeaking ? "⏹ Stop Speaking" : "🔊 Speak";
                if (ImGui::menuItem(speakMenuText))
                {
                    if (thisMessageSpeaking)
                    {
                        stopSpeaking();
                    }
                    else
                    {
                        speakText(label, messageIndex);
                    }
                }
            }

            ImGui::separator();

            // Only allow editing our own (user) messages
            if (isUser && ImGui::menuItem("✏ Edit"))
            {
                if (currentlyRenderingSessionIndex >= 0 && currentlyRenderingSessionIndex < sessionManager.getSessionCount())
                {
                    ChatSession& s = sessionManager.getSession(currentlyRenderingSessionIndex);
                    s.input = label;                   // move text to prompt
                    s.focusPromptRequested = true;     // focus prompt on next frame
                    s.selectAllPromptRequested = true; // ensure select-all even if same text
                    s.editingIndex = messageIndex;     // mark message being edited
                }
            }
            ImGui::endPopup();
        }

        // Always reserve vertical space for the toolbar to prevent layout shift
        ImGui::setCursorScreenPos(ImVec2(pMin.x, pMax.y + toolbarHeight + 2.0f));
    }

    void ChatView::onKeyPressed(int key, int mods)
    {
    }

    void ChatView::appendUser(int index, String const& text)
    {
        if (index >= 0 && index < sessionManager.getSessionCount())
        {
            sessionManager.getSession(index).history.append({"user", text});
            auto now = std::chrono::system_clock::now();
            auto epoch = std::chrono::duration_cast<std::chrono::seconds>(now.time_since_epoch()).count();
            sessionManager.getSession(index).lastUsedEpochSec = static_cast<double>(epoch);
            autoSaveSessions();
        }
    }

    void ChatView::appendAssistant(int index, String const& text)
    {
        if (index >= 0 && index < sessionManager.getSessionCount())
        {
            sessionManager.getSession(index).history.append({"assistant", text});
            auto now = std::chrono::system_clock::now();
            auto epoch = std::chrono::duration_cast<std::chrono::seconds>(now.time_since_epoch()).count();
            sessionManager.getSession(index).lastUsedEpochSec = static_cast<double>(epoch);
            autoSaveSessions();

            // Check auto-speak setting and trigger speech if enabled
            if (auto* settings = MOSAIC_SERVICE(SettingsService))
            {
                bool autoSpeak = ExtensionSettings::get<bool>("autoSpeak");
                if (autoSpeak && getTTSProvider() && !text.isEmpty())
                {
                    // Get the message index for the newly added assistant message
                    int messageIndex = static_cast<int>(sessionManager.getSession(index).history.getCount()) - 1;
                    speakText(text, messageIndex);
                }
            }
        }
    }

    void ChatView::sendMessageForSession(int index, String const& prompt)
    {
        if (index < 0 || index >= sessionManager.getSessionCount())
        {
            return;
        }

        if (!llmProvider)
        {
            MOSAIC_LOG_ERROR("AI.Chat", "Cannot send message: No LLM provider available");
            return;
        }

        ChatSession& s = sessionManager.getSession(index);
        // Build the outgoing user message, including any pending attachments
        Message userMsg{"user", prompt};
        if (!s.pendingImagePaths.isEmpty())
        {
            userMsg.imageFilePaths = s.pendingImagePaths;
        }
        s.history.append(std::move(userMsg));
        auto now = std::chrono::system_clock::now();
        auto epoch = std::chrono::duration_cast<std::chrono::seconds>(now.time_since_epoch()).count();
        s.lastUsedEpochSec = static_cast<double>(epoch);
        // Clear pending attachments once enqueued
        s.pendingImagePaths.removeAll();
        autoSaveSessions();
        s.sending = true;
        s.scrollToEnd = true;

        // Get conversation history for this session
        Vector<Message> history = s.history;
        String instructions = s.assistantInstructions;
        String conversationId = s.lastResponseId;

        // Create callbacks for provider
        auto streamingCallback = [this, index](LlmStreamingChunk chunk)
        {
            onStreamingChunk(index, chunk);
        };

        auto completionCallback = [this, index](LlmResult result, String response, String responseId)
        {
            onMessageReceived(index, result, response, responseId);
        };

        auto loggingCallback = [this, index](LlmApiLogEntry logEntry)
        {
            onApiLogReceived(index, logEntry);
        };

        // Update provider configuration with selected operation
        LlmConfiguration currentConfig = llmProvider->getConfiguration();
        currentConfig.operation = s.selectedOperation;

        if (llmProvider->configure(currentConfig))
        {
            // Send message using provider
            if (enableStreaming)
            {
                llmProvider->sendMessageWithHistoryStreaming(
                    history,
                    instructions,
                    conversationId,
                    streamingCallback,
                    completionCallback,
                    loggingCallback);
            }
            else
            {
                llmProvider->sendMessageWithHistory(
                    history,
                    instructions,
                    conversationId,
                    completionCallback,
                    loggingCallback);
            }
        }
        else
        {
            MOSAIC_LOG_ERROR("AI.Chat", "Failed to configure provider with operation");
            onMessageReceived(index, {false, "Failed to configure provider"}, "", "");
        }
    }

    int ChatView::getLineCount(String const& text) const
    {
        if (text.isEmpty())
            return 1;
        int lines = 1;
        for (char c : text)
        {
            if (c == '\n')
                ++lines;
        }
        return lines;
    }

    void ChatView::loadSettings()
    {
        SettingsService* settingsService = MOSAIC_SERVICE(SettingsService);
        if (settingsService == nullptr)
        {
            return;
        }

        // Cache frequently used settings
        String selectedProviderType = [&]()
        {
            if (auto* ss = MOSAIC_SERVICE(SettingsService))
                return ss->get<String>("Mosaic.AI.Chat/llmProvider");
            return String();
        }();
        // Ask the current provider for its defaults
        if (!llmProvider)
        {
            llmProvider = getLlmProvider();
        }

        if (llmProvider)
        {
            String defaultModel = llmProvider->getDefaultModel();
            if (!defaultModel.isEmpty())
                model = defaultModel;
            enableStreaming = llmProvider->getDefaultEnableStreaming();
        }

        // Load global instructions as fallback for new sessions
        String globalInstructions = ExtensionSettings::get<String>("assistantInstructions");

        // Apply global instructions to existing sessions that don't have instructions yet
        for (int i = 0; i < sessionManager.getSessionCount(); ++i)
        {
            ChatSession& session = sessionManager.getSession(i);
            if (session.assistantInstructions.isEmpty() && !globalInstructions.isEmpty())
            {
                session.assistantInstructions = globalInstructions;
            }
        }

        // Use Color type directly - no manual parsing needed
        colorUserBg = UI::toImVec4(ExtensionSettings::get<Color>("ui/userBg"));
        colorUserBorder = UI::toImVec4(ExtensionSettings::get<Color>("ui/userBorder"));
        colorUserText = UI::toImVec4(ExtensionSettings::get<Color>("ui/userText"));
        colorAssistantBg = UI::toImVec4(ExtensionSettings::get<Color>("ui/assistantBg"));
        colorAssistantBorder = UI::toImVec4(ExtensionSettings::get<Color>("ui/assistantBorder"));
        colorAssistantText = UI::toImVec4(ExtensionSettings::get<Color>("ui/assistantText"));
    }

    void ChatView::renderToolBar()
    {
        if (UI::Toolbar::begin("AIChatToolBar"))
        {
            UI::Toolbar::rowWithRightButtons(
                [&]()
                {
                    LlmConfiguration currentConfig = llmProvider ? llmProvider->getConfiguration() : LlmConfiguration{};
                    bool const disableAll = currentConfig.apiKey.isEmpty();
                    ImGui::beginDisabled(disableAll);

                    if (ImGui::button("➕ New Chat"))
                    {
                        newSession();
                    }
                    ImGui::sameLine();

                    if (ImGui::button("👁 Views"))
                    {
                        ImGui::openPopup("AIChatViewsPopup");
                    }

                    if (ImGui::beginPopup("AIChatViewsPopup"))
                    {
                        ImGui::textDisabled("PANELS");
                        ImGui::separator();
                        ImGui::menuItem("🧪 API Inspector", nullptr, &showApiInspectorPanel);
                        ImGui::menuItem("📝 Instructions", nullptr, &showInstructionsPanel);
                        ImGui::menuItem("🕘 History", nullptr, &showHistoryPanel);
                        ImGui::endPopup();
                    }
                    ImGui::endDisabled();
                },
                [](float)
                {
                },
                {"…##AIChatActions", "⚙ Settings##AIChatSettings"},
                [&]()
                {
                    LlmConfiguration currentConfig = llmProvider ? llmProvider->getConfiguration() : LlmConfiguration{};
                    bool const disableAll = currentConfig.apiKey.isEmpty();
                    ImGui::beginDisabled(disableAll);

                    if (ImGui::button("…##AIChatActions"))
                    {
                        ImGui::openPopup("AIChatToolbarMenu");
                    }

                    if (ImGui::beginPopup("AIChatToolbarMenu"))
                    {
                        if (ImGui::menuItem((String(UI::Codicon::X) + " Close Tab"), nullptr, false, sessionManager.hasValidActiveSession()))
                        {
                            if (sessionManager.hasValidActiveSession())
                            {
                                sessionManager.closeSession(sessionManager.getActiveSessionIndex());
                                autoSaveSessions();
                            }
                        }

                        if (ImGui::menuItem((String(UI::Codicon::CloseAll) + " Close Others"), nullptr, false, sessionManager.getSessionCount() > 1))
                        {
                            sessionManager.closeAllOtherSessions();
                            autoSaveSessions();
                        }

                        ImGui::separator();

                        if (ImGui::menuItem((String(UI::Codicon::Edit) + " Rename..."), nullptr, false, sessionManager.hasValidActiveSession()))
                        {
                            promptRenameSession(sessionManager.getActiveSessionIndex());
                        }
                        ImGui::endPopup();
                    }

                    ImGui::sameLine();

                    if (ImGui::button("⚙ Settings##AIChatSettings"))
                    {
                        openChatSettings();
                    }
                    ImGui::endDisabled();
                });
            UI::Toolbar::end();
        }
    }

    static String formatTimeDiffHumanReadable(double secondsAgo)
    {
        if (secondsAgo < 60.0)
        {
            int s = static_cast<int>(secondsAgo + 0.5);
            return StringUtilities::toString(s) + " seconds ago";
        }
        double minutes = secondsAgo / 60.0;
        if (minutes < 60.0)
        {
            int m = static_cast<int>(minutes + 0.5);
            if (m == 1)
                return "1 minute ago";
            return StringUtilities::toString(m) + " minutes ago";
        }
        double hours = minutes / 60.0;
        if (hours < 24.0)
        {
            int h = static_cast<int>(hours + 0.5);
            if (h == 1)
                return "1 hour ago";
            return StringUtilities::toString(h) + " hours ago";
        }
        int days = static_cast<int>(hours / 24.0 + 0.5);
        if (days == 1)
            return "Yesterday";
        return StringUtilities::toString(days) + " days ago";
    }

    String ChatView::formatRelativeAgo(double epochSec)
    {
        if (epochSec <= 0.0)
            return String();
        auto now = std::chrono::system_clock::now();
        auto nowEpoch = std::chrono::duration_cast<std::chrono::seconds>(now.time_since_epoch()).count();
        double diff = static_cast<double>(nowEpoch) - epochSec;
        if (diff < 0)
            diff = 0;
        return formatTimeDiffHumanReadable(diff);
    }

    void ChatView::renderHistoryPanel()
    {
        if (!storageService)
        {
            ImGui::textDisabled("Storage unavailable.");
            return;
        }

        if (ImGui::button("🗑 Clear All"))
        {
            if (windowService)
            {
                auto thenable = windowService->showWarningMessage("Clear all chat history? This action cannot be undone.", {"Cancel", "Clear"});
                thenable->onResolve([this](String const& choice)
                                    {
                                        if (choice == "Clear")
                                        {
                                            sessionManager.clearAllSessions();
                                            autoSaveSessions();
                                        }
                                    });
            }
        }
        ImGui::separator();

        ImGui::TableFlags tf = ImGui::TableFlags::SizingStretchProp | ImGui::TableFlags::RowBg | ImGui::TableFlags::BordersInnerV | ImGui::TableFlags::NoSavedSettings | ImGui::TableFlags::ScrollY;
        if (ImGui::beginTable("history-table", 2, tf))
        {
            ImGui::tableSetupColumn("Title", ImGui::TableColumnFlags::WidthStretch);
            ImGui::tableSetupColumn("Updated", ImGui::TableColumnFlags::WidthFixed, 120.0f);
            ImGui::tableHeadersRow();

            // Build sorted indices by lastUsed (desc)
            Vector<int> indices;
            indices.reserve(sessionManager.getSessionCount());

            for (int i = 0; i < sessionManager.getSessionCount(); ++i)
                indices.append(i);
            std::sort(indices.begin(), indices.end(), [&](int a, int b)
                      {
                          double la = sessionManager.getSession(a).lastUsedEpochSec;
                          double lb = sessionManager.getSession(b).lastUsedEpochSec;
                          if (la == lb)
                          {
                              double ca = sessionManager.getSession(a).createdEpochSec;
                              double cb = sessionManager.getSession(b).createdEpochSec;
                              if (ca == cb)
                                  return sessionManager.getSession(a).title < sessionManager.getSession(b).title;
                              return ca > cb; // newer first
                          }
                          return la > lb; // most recent first
                      });

            bool deletedThisFrame = false;

            for (int sortedIdx = 0; sortedIdx < (int)indices.getCount(); ++sortedIdx)
            {
                int i = indices[sortedIdx];
                if (i < 0 || i >= sessionManager.getSessionCount())
                    continue;
                ChatSession& s = sessionManager.getSession(i);
                ImGui::tableNextRow();
                ImGui::tableSetColumnIndex(0);

                // Reserve space on the left for the provider icon, then draw the selectable next to it
                float const lineH = ImGui::GetTextLineHeightWithSpacing();
                float const frameH = ImGui::GetFrameHeight();
                float const iconSize = std::max(12.0f, frameH - 2.0f);
                ImGui::dummy(ImVec2(iconSize, lineH));
                ImVec2 iconMin = ImGui::GetItemRectMin();
                ImVec2 iconMax = ImGui::GetItemRectMax();
                ImGui::sameLine(0.0f, ImGui::getStyle().ItemInnerSpacing.x);

                String rowLabel = (s.title.isEmpty() ? String("New Chat") : s.title) + String("##history-row-") + StringUtilities::toString(i);
                ImGui::SelectableFlags sflags = ImGui::SelectableFlags::SpanAllColumns | ImGui::SelectableFlags::AllowOverlap | ImGui::SelectableFlags::AllowDoubleClick;
                bool rowClicked = ImGui::selectable(rowLabel, selectedHistoryIndex == i, sflags, ImVec2(0, lineH));

                // Draw provider icon inside the reserved slot to the left
                if (!s.providerType.isEmpty())
                {
                    TypeId providerTypeId = TypeRegistry::get().getTypeIdFromName(s.providerType);

                    if (providerTypeId.isValid())
                    {
                        if (auto* extService = MOSAIC_SERVICE(ExtensionService))
                        {
                            if (ExtensionInfo* info = extService->getExtensionForType(providerTypeId))
                            {
                                bool drew = false;
                                if (!info->iconPath.isEmpty() && imageCache)
                                {
                                    if (CachedImage const* imageBuffer = imageCache->getImage(info->iconPath))
                                    {
                                        if (imageBuffer->textureId != 0)
                                        {
                                            ImVec2 pos(iconMin.x + ImGui::getStyle().FramePadding.x, iconMin.y + (lineH - iconSize) * 0.5f);
                                            ImGui::GetWindowDrawList()->AddImage((void*)(intptr_t)imageBuffer->textureId, pos, ImVec2(pos.x + iconSize, pos.y + iconSize));
                                            drew = true;
                                        }
                                    }
                                }
                                if (!drew)
                                {
                                    // Fallback emoji positioned similar to image
                                    String iconText = info->iconEmoji.isEmpty() ? String("🧩") : info->iconEmoji;
                                    ImVec2 pos(iconMin.x + ImGui::getStyle().FramePadding.x, iconMin.y + (lineH - ImGui::GetTextLineHeight()) * 0.5f);
                                    ImGui::getWindowDrawContext().addText(pos, ImGui::getColorU32(ImGui::Color::Text), iconText);
                                }

                                // Tooltip when hovering the icon slot
                                ImVec2 mouse = ImGui::GetMousePos();
                                bool hoverIcon = mouse.x >= iconMin.x && mouse.x <= iconMax.x && mouse.y >= iconMin.y && mouse.y <= iconMax.y;
                                if (hoverIcon)
                                {
                                    String tip = info->title.isEmpty() ? info->name : info->title;
                                    ImGui::setTooltip(tip);
                                }
                            }
                        }
                    }
                }

                // Context menu per row: Open, Rename, Delete (attach to the selectable)
                if (ImGui::beginPopupContextItem((String("ctx-hist-") + StringUtilities::toString(i))))
                {
                    selectedHistoryIndex = i;

                    if (ImGui::menuItem("📂 Open"))
                    {
                        sessionManager.openSession(i);
                        autoSaveSessions();
                        pendingFocusSessionIndex = i;
                    }
                    ImGui::separator();

                    if (ImGui::menuItem("✏ Rename..."))
                    {
                        if (windowService)
                        {
                            UI::InputBoxOptions options;
                            options.title = "Rename Chat";
                            options.value = s.title.isEmpty() ? String("New Chat") : s.title;
                            options.modal = true;
                            auto thenable = windowService->showInputBox(options);
                            thenable->onResolve([this, i](String const& newName)
                                                {
                                                    if (!newName.isEmpty() && i >= 0 && i < sessionManager.getSessionCount())
                                                    {
                                                        sessionManager.renameSession(i, newName);
                                                        autoSaveSessions();
                                                    }
                                                });
                        }
                    }
                    ImGui::separator();

                    if (ImGui::menuItem("🗑 Delete"))
                    {
                        // Delete session permanently
                        sessionManager.deleteSession(i);
                        autoSaveSessions();
                        deletedThisFrame = true;
                    }
                    ImGui::endPopup();
                }

                if (rowClicked)
                {
                    selectedHistoryIndex = i;

                    if (ImGui::isMouseDoubleClicked(ImGui::MouseButton::Left))
                    {
                        bool wasOpen = s.opened;
                        sessionManager.openSession(i);
                        autoSaveSessions();
                        if (wasOpen)
                        {
                            pendingFocusSessionIndex = i;
                        }
                    }
                }

                ImGui::tableSetColumnIndex(1);
                String when = formatRelativeAgo(s.lastUsedEpochSec);
                ImGui::text(when.isEmpty() ? "" : when);
            }

            if (!deletedThisFrame)
            {
                // no-op; table will end
            }
            ImGui::endTable();
        }
    }

    void ChatView::openChatSettingsToCategory(String const& categoryId)
    {
        MOSAIC_WITH_SERVICE(UI::ViewService, {
            String id = service->getFirstViewOfType("tool.settings");
            if (id.isEmpty())
                id = service->createView("tool.settings");
            if (!id.isEmpty())
            {
                service->openViewWith("tool.settings", categoryId);
                service->focusView(id);
            }
        });
    }

    int ChatView::PromptCharFilter(ImGuiInputTextCallbackData* data)
    {
        PromptCallbackUserData* ud = static_cast<PromptCallbackUserData*>(data->UserData);
        ChatView* self = ud->self;
        if (ud->sessionIndex < 0 || ud->sessionIndex >= self->sessionManager.getSessionCount())
            return 0;
        ChatSession& s = self->sessionManager.getSession(ud->sessionIndex);

        // We only care about Enter presses here
        if (data->EventFlag == ImGuiInputTextFlags_CallbackCharFilter)
        {
            if (data->EventChar == '\n' || data->EventChar == '\r')
            {
                ImGuiIO const& io = ImGui::GetIO();
                bool hasModifier = io.KeyCtrl || io.KeySuper; // Ctrl or Command
                if (hasModifier)
                {
                    // Allow newline insertion, also cap lines later
                    return 0; // keep char
                }
                else
                {
                    // Block newline and request send
                    s.requestSend = true;
                    return 1; // filter out char
                }
            }
        }
        return 0;
    }

    void ChatView::requestModelsRefresh()
    {
        if (modelsLoading || !llmProvider)
            return;

        modelsLoading = true;
        modelsError.removeAll();
        availableModels.removeAll();

        // Use provider to fetch models
        llmProvider->requestModels(
            [this](LlmResult result, Vector<LlmModel> models)
            {
                onModelsReceived(result, models);
            });
    }

    void ChatView::onModelsReceived(LlmResult result, Vector<LlmModel> models)
    {
        modelsLoading = false;
        modelsFetched = true;

        if (result.success)
        {
            availableModels = std::move(models);
            modelsError.removeAll();

            // Sort models alphabetically (case-insensitive)
            std::sort(availableModels.begin(), availableModels.end(), [](LlmModel const& a, LlmModel const& b)
                      {
                          String al = a.id;
                          String bl = b.id;
                          for (auto& c : al)
                              c = (char)tolower(c);
                          for (auto& c : bl)
                              c = (char)tolower(c);
                          return al < bl;
                      });

            // Determine selected model, preferring provider's saved default
            if (!availableModels.isEmpty())
            {
                auto modelExists = [this]() -> bool
                {
                    for (auto const& m : availableModels)
                    {
                        if (m.id == model)
                            return true;
                    }

                    return false;
                };

                String providerDefault;
                if (llmProvider)
                    providerDefault = llmProvider->getDefaultModel();

                auto existsInList = [this](String const& id) -> bool
                {
                    if (id.isEmpty())
                        return false;

                    for (auto const& m : availableModels)
                        if (m.id == id)
                            return true;
                    return false;
                };

                if (!modelExists())
                {
                    if (existsInList(providerDefault))
                        model = providerDefault; // respect saved provider default
                    else
                        model = availableModels.front().id; // fallback to first available
                }

                // Apply selected model to provider configuration (do not persist here)
                if (llmProvider)
                {
                    LlmConfiguration cfg = llmProvider->getConfiguration();
                    cfg.model = model;
                    llmProvider->configure(cfg);
                }
            }
        }
        else
        {
            availableModels.removeAll();
            modelsError = result.error;

            // Show notification if there was an error fetching models
            if (NotificationService* notificationService = MOSAIC_SERVICE(NotificationService))
            {
                notificationService->addNotification("AI Chat Models",
                                                     String("Failed to fetch available models: ") + modelsError,
                                                     NotificationType::Warning);
            }
        }
    }

    // Helper: format relative seconds as HH:MM:SS.mmm
    static String FormatRelativeTime(double seconds)
    {
        if (seconds < 0.0)
            seconds = 0.0;
        int total_ms = static_cast<int>(seconds * 1000.0 + 0.5);
        int ms = total_ms % 1000;
        total_ms /= 1000;
        int s = total_ms % 60;
        total_ms /= 60;
        int m = total_ms % 60;
        total_ms /= 60;
        int h = total_ms;
        char buf[32];
        if (h > 0)
            snprintf(buf, sizeof(buf), "%d:%02d:%02d.%03d", h, m, s, ms);
        else
            snprintf(buf, sizeof(buf), "%02d:%02d.%03d", m, s, ms);
        return String(buf);
    }

    // Helper: render a JSON value as an ImGui tree
    static void RenderJsonTreeNode(nlohmann::json const& j, StringView labelPrefix, int id, bool defaultOpen = false)
    {
        using json = nlohmann::json;
        String label = labelPrefix.isEmpty() ? String(labelPrefix) + ": " : String();
        if (j.is_object())
        {
            label += "{ }";
            if (defaultOpen)
            {
                ImGui::setNextItemOpen(true, ImGui::Cond::Appearing);
            }

            if (ImGui::treeNodeEx((void*)(intptr_t)id, ImGui::TreeNodeFlags::OpenOnArrow | ImGui::TreeNodeFlags::SpanFullWidth, label))
            {
                int childId = 0;
                for (auto iter = j.begin(); iter != j.end(); ++iter, ++childId)
                {
                    String key = iter.key();
                    RenderJsonTreeNode(iter.value(), key, (id * 1315423911) ^ childId, defaultOpen);
                }
                ImGui::TreePop();
            }
        }
        else if (j.is_array())
        {
            label += "[ ]";
            if (defaultOpen)
            {
                ImGui::setNextItemOpen(true, ImGui::Cond::Appearing);
            }

            if (ImGui::treeNodeEx((void*)(intptr_t)id, ImGui::TreeNodeFlags::OpenOnArrow | ImGui::TreeNodeFlags::SpanFullWidth, label))
            {
                int idx = 0;
                for (auto const& v : j)
                {
                    char buf[32];
                    snprintf(buf, sizeof(buf), "[%d]", idx);
                    RenderJsonTreeNode(v, buf, (id * 2654435761U) ^ idx, defaultOpen);
                    ++idx;
                }
                ImGui::TreePop();
            }
        }
        else
        {
            // Leaf: render inline value
            String val;
            if (j.is_string())
                val = String("\"") + j.get<String>() + "\"";
            else if (j.is_boolean())
                val = j.get<bool>() ? "true" : "false";
            else if (j.is_number())
                val = j.dump();
            else if (j.is_null())
                val = "null";
            String line = (labelPrefix.isEmpty() ? String() : String(labelPrefix) + ": ") + val;
            ImGui::treeNodeEx((void*)(intptr_t)id, ImGui::TreeNodeFlags::Leaf | ImGui::TreeNodeFlags::NoTreePushOnOpen | ImGui::TreeNodeFlags::SpanFullWidth, line);
        }
    }

    void ChatView::renderApiInspectorForSession(ChatSession& s, int sessionIndex)
    {
        ImGui::pushID(sessionIndex);
        if (ImGui::beginChild("api-inspector", ImVec2(0, 0), ImGui::ChildFlags::None))
        {
            // Two-pane layout with resizable horizontal splitter: top list, bottom details
            float const splitterThickness = 4.0f;
            float const fullW = ImGui::getContentSize().x;
            float const fullH = ImGui::getContentSize().y;
            if (apiInspectorTopHeight <= 0.0f)
                apiInspectorTopHeight = fullH * 0.5f;
            apiInspectorTopHeight = std::min(std::max(apiInspectorTopHeight, 0.0f), std::max(0.0f, fullH - splitterThickness));
            float bottomH = std::max(0.0f, fullH - splitterThickness - apiInspectorTopHeight);

            // Top: requests table
            ImGui::beginChild("api-list", ImVec2(0, apiInspectorTopHeight), ImGui::ChildFlags::None, ImGui::WindowFlags::NoScrollWithMouse);
            // Match HexView inspector table look & feel
            ImGui::TableFlags tf = ImGui::TableFlags::SizingStretchProp | ImGui::TableFlags::RowBg | ImGui::TableFlags::BordersInnerV | ImGui::TableFlags::NoSavedSettings | ImGui::TableFlags::ScrollY;
            if (ImGui::beginTable("api-table", 4, tf))
            {
                ImGui::tableSetupColumn("Time", ImGui::TableColumnFlags::WidthFixed, 70.0f);
                ImGui::tableSetupColumn("Endpoint", ImGui::TableColumnFlags::WidthFixed, 100.0f);
                ImGui::tableSetupColumn("Model", ImGui::TableColumnFlags::WidthStretch);
                ImGui::tableSetupColumn("Status", ImGui::TableColumnFlags::WidthFixed, 80.0f);
                ImGui::tableHeadersRow();

                for (int i = 0; i < (int)s.apiLogs.getCount(); ++i)
                {
                    auto& e = s.apiLogs[i];
                    ImGui::tableNextRow();
                    ImGui::tableSetColumnIndex(0);
                    bool selected = (s.selectedApiIndex == i);
                    ImGui::SelectableFlags sflags = ImGui::SelectableFlags::SpanAllColumns | ImGui::SelectableFlags::AllowOverlap;
                    float rowH = ImGui::GetTextLineHeightWithSpacing();

                    if (ImGui::selectable(("##apirow-" + StringUtilities::toString(i)), selected, sflags, ImVec2(0, rowH)))
                    {
                        s.selectedApiIndex = i;
                    }
                    // Open row context menu on right-click anywhere on the row; ensure selection
                    if (ImGui::isItemClicked(ImGui::MouseButton::Right))
                    {
                        s.selectedApiIndex = i;
                        ImGui::openPopup(("apirow-menu-" + StringUtilities::toString(i)));
                    }

                    // Row cells content
                    ImGui::sameLine(0.0f, 0.0f);
                    ImGui::alignTextToFramePadding();
                    ImGui::text(FormatRelativeTime(e.timeSec));

                    ImGui::tableSetColumnIndex(1);
                    ImGui::alignTextToFramePadding();
                    ImGui::text(e.endpointName);

                    ImGui::tableSetColumnIndex(2);
                    ImGui::alignTextToFramePadding();
                    ImGui::text(e.model);

                    ImGui::tableSetColumnIndex(3);
                    ImGui::alignTextToFramePadding();
                    ImGui::text(e.status);

                    // Context menu on selected row only
                    if (s.selectedApiIndex == i && ImGui::beginPopup((String("apirow-menu-") + StringUtilities::toString(i)).asPointer()))
                    {
                        if (ImGui::menuItem("📋 Copy Request"))
                            MOSAIC_WITH_SERVICE(SystemService, {
                                service->copyToClipboard(e.requestJson);
                            });
                        if (ImGui::menuItem("📋 Copy Response"))
                            MOSAIC_WITH_SERVICE(SystemService, {
                                service->copyToClipboard(e.responseJson);
                            });
                        ImGui::endPopup();
                    }
                }
                ImGui::endTable();
            }
            ImGui::endChild();

            // Splitter with visible handle and correct cursor
            ImVec2 splitterSize(fullW, splitterThickness);
            ImGui::invisibleButton("##api_splitter", splitterSize, ImGui::ButtonFlags::MouseButtonLeft);
            ImVec2 const splitMin = ImGui::GetItemRectMin();
            ImVec2 const splitMax = ImGui::GetItemRectMax();
            ImU32 splitCol = ImGui::getColorU32(ImGui::Color::Separator);
            ImGui::GetWindowDrawList()->AddRectFilled(splitMin, splitMax, splitCol);
            if (ImGui::isItemHovered())
            {
                ImGui::setMouseCursor(ImGui::MouseCursor::ResizeNS);
            }

            if (ImGui::isItemActive())
            {
                float const dy = ImGui::GetIO().MouseDelta.y;
                apiInspectorTopHeight = std::min(std::max(apiInspectorTopHeight + dy, 0.0f), std::max(0.0f, fullH - splitterThickness));
            }

            // Bottom: details
            ImGui::beginChild("api-details", ImVec2(0, bottomH), ImGui::ChildFlags::None);
            int idx = s.selectedApiIndex;
            if (idx >= 0 && idx < (int)s.apiLogs.getCount())
            {
                auto const& e = s.apiLogs[idx];
                if (ImGui::beginTabBar("api-tabs"))
                {
                    if (ImGui::beginTabItem("Request"))
                    {
                        ImGui::beginChild("api-req", ImVec2(0, 0), ImGui::ChildFlags::None);
                        ImGui::textFormat("Bytes: {}", e.requestBytes);
                        ImGui::separator();
                        // JSON tree for request (fallback to text if parse fails)
                        try
                        {
                            nlohmann::json j = nlohmann::json::parse(e.requestJson);
                            RenderJsonTreeNode(j, nullptr, 1, true);
                        }
                        catch (...)
                        {
                            ImGui::beginChild("api-req-raw", ImVec2(0, 0), ImGui::ChildFlags::None, ImGui::WindowFlags::HorizontalScrollbar);
                            ImGui::text(e.requestJson);
                            ImGui::endChild();
                        }
                        // Tab context menu: only Copy for corresponding data
                        if (ImGui::beginPopupContextWindow("ApiReqCtx", ImGui::PopupFlags::MouseButtonRight))
                        {
                            if (ImGui::menuItem("📋 Copy"))
                                MOSAIC_WITH_SERVICE(SystemService, { service->copyToClipboard(e.requestJson); });
                            ImGui::endPopup();
                        }
                        ImGui::endChild();
                        ImGui::endTabItem();
                    }

                    if (ImGui::beginTabItem("Response"))
                    {
                        ImGui::beginChild("api-resp", ImVec2(0, 0), ImGui::ChildFlags::None);
                        ImGui::textFormat("Bytes: {}", e.responseBytes);
                        ImGui::separator();
                        try
                        {
                            nlohmann::json j = nlohmann::json::parse(e.responseJson);
                            RenderJsonTreeNode(j, nullptr, 2, true);
                        }
                        catch (...)
                        {
                            ImGui::beginChild("api-resp-raw", ImVec2(0, 0), ImGui::ChildFlags::None, ImGui::WindowFlags::HorizontalScrollbar);
                            ImGui::text(e.responseJson);
                            ImGui::endChild();
                        }

                        if (ImGui::beginPopupContextWindow("ApiRespCtx", ImGui::PopupFlags::MouseButtonRight))
                        {
                            if (ImGui::menuItem("📋 Copy"))
                                MOSAIC_WITH_SERVICE(SystemService, { service->copyToClipboard(e.responseJson); });
                            ImGui::endPopup();
                        }
                        ImGui::endChild();
                        ImGui::endTabItem();
                    }

                    if (ImGui::beginTabItem("Parsed"))
                    {
                        ImGui::beginChild("api-parsed", ImVec2(0, 0), ImGui::ChildFlags::None, ImGui::WindowFlags::HorizontalScrollbar);
                        ImGui::textWrapped(e.parsedText);
                        if (ImGui::beginPopupContextWindow("ApiParsedCtx", ImGui::PopupFlags::MouseButtonRight))
                        {
                            if (ImGui::menuItem("📋 Copy"))
                                MOSAIC_WITH_SERVICE(SystemService, { service->copyToClipboard(e.parsedText); });
                            ImGui::endPopup();
                        }
                        ImGui::endChild();
                        ImGui::endTabItem();
                    }
                    ImGui::endTabBar();
                }
            }
            ImGui::endChild();
        }
        ImGui::endChild();
        ImGui::popID();
    }

    void ChatView::renderInstructionsPanel()
    {
        ImGui::beginChild("instructions-panel", ImVec2(0, 0), ImGui::ChildFlags::None);

        if (!sessionManager.hasValidActiveSession())
        {
            ImGui::textDisabled("No chat selected.");
            ImGui::endChild();
            return;
        }

        ChatSession& activeSession = sessionManager.getActiveSession();

        // Header with edit/save button
        ImGui::pushStyleVar(ImGui::StyleVar::ItemSpacing, ImVec2(8.0f, 4.0f));

        if (!activeSession.instructionsEditMode)
        {
            if (ImGui::button("✏️ Edit"))
            {
                activeSession.instructionsEditMode = true;
                activeSession.instructionsEditBuffer = activeSession.assistantInstructions;
            }
            ImGui::sameLine();
            ImGui::textDisabled("Assistant Instructions");
        }
        else
        {
            if (ImGui::button("💾 Save"))
            {
                activeSession.assistantInstructions = activeSession.instructionsEditBuffer;
                activeSession.instructionsEditMode = false;
                autoSaveSessions();

                // Save per-session instructions to settings (optional global fallback)
                if (SettingsService* settings = MOSAIC_SERVICE(SettingsService))
                {
                    settings->set<String>("Mosaic.AI.Chat/assistantInstructions", activeSession.assistantInstructions);
                }

                // Apply to other sessions that don't have custom instructions
                for (int i = 0; i < sessionManager.getSessionCount(); ++i)
                {
                    if (i != sessionManager.getActiveSessionIndex()) // Don't overwrite current session
                    {
                        ChatSession& session = sessionManager.getSession(i);
                        if (session.assistantInstructions.isEmpty())
                        {
                            session.assistantInstructions = activeSession.assistantInstructions;
                        }
                    }
                }
            }
            ImGui::sameLine();
            if (ImGui::button("❌ Cancel"))
            {
                activeSession.instructionsEditMode = false;
                activeSession.instructionsEditBuffer.removeAll();
            }
            ImGui::sameLine();
            ImGui::textDisabled("Editing Instructions");
        }

        ImGui::popStyleVar();
        ImGui::separator();

        if (!activeSession.instructionsEditMode)
        {
            // Read-only display
            ImGui::beginChild("instructions-readonly", ImVec2(0, 0), ImGui::ChildFlags::None, ImGui::WindowFlags::HorizontalScrollbar);

            if (activeSession.assistantInstructions.isEmpty())
            {
                ImGui::pushStyleColor(ImGui::Color::Text, ImGui::getStyleColorVec4(ImGui::Color::TextDisabled));
                ImGui::textWrapped("No instructions set.");
                ImGui::popStyleColor();
            }
            else
            {
                ImGui::textWrapped(activeSession.assistantInstructions);
            }

            // Context menu for copying
            if (ImGui::beginPopupContextWindow("InstructionsContextMenu"))
            {
                if (ImGui::menuItem("📋 Copy"))
                {
                    MOSAIC_WITH_SERVICE(SystemService, { service->copyToClipboard(activeSession.assistantInstructions); });
                }
                ImGui::endPopup();
            }

            ImGui::endChild();
        }
        else
        {
            // Edit mode
            ImGui::beginChild("instructions-edit", ImVec2(0, 0), ImGui::ChildFlags::None);

            ImGui::pushStyleColor(ImGui::Color::Text, ImGui::getStyleColorVec4(ImGui::Color::TextDisabled));
            ImGui::textWrapped("Enter custom instructions that will be sent with each message to guide the assistant's behavior:");
            ImGui::popStyleColor();
            ImGui::spacing();

            float const textHeight = ImGui::getContentSize().y - ImGui::GetFrameHeightWithSpacing();

            ImGui::inputTextMultiline(
                "##instructions-edit",
                activeSession.instructionsEditBuffer,
                ImVec2(-1, textHeight),
                ImGui::InputTextFlags::AllowTabInput);

            // Focus when first shown (entering edit mode)
            if (ImGui::isItemVisible() && ImGui::isItemActive() == false)
            {
                // ImGui::SetKeyboardFocusHere(-1); // -1 means focus the last item
            }

            // Cancel edit mode with Escape key (same as clicking Cancel button)
            if (ImGui::IsKeyPressed(ImGuiKey_Escape))
            {
                activeSession.instructionsEditMode = false;
                activeSession.instructionsEditBuffer.removeAll();
            }

            ImGui::endChild();
        }

        ImGui::endChild();
    }

    void ChatView::resendAfterEdit(int index, int editedIndex)
    {
        if (index < 0 || index >= sessionManager.getSessionCount() || !llmProvider)
            return;

        ChatSession& sess = sessionManager.getSession(index);
        if (editedIndex < 0 || editedIndex >= (int)sess.history.getCount())
            return;

        // Drop all messages after the edited one
        if ((int)sess.history.getCount() > editedIndex + 1)
        {
            // Stop speech if currently speaking message will be trimmed
            if (currentlySpeakingMessageIndex > editedIndex && isSpeaking())
            {
                stopSpeaking();
            }
            sess.history.removeRange(sess.history.begin() + editedIndex + 1, sess.history.end());
        }

        // For conversation tracking: when editing, clear the conversation ID to restart
        sess.lastResponseId.removeAll();

        // Re-send starting from edited message without adding a new user bubble
        sess.sending = true;
        sess.scrollToEnd = true;

        // Get conversation history up to the edited message
        Vector<Message> history = sess.history;
        String instructions = sess.assistantInstructions;
        String conversationId; // Empty to start new conversation branch

        // Create callbacks for provider
        auto streamingCallback = [this, index](LlmStreamingChunk chunk)
        {
            onStreamingChunk(index, chunk);
        };

        auto completionCallback = [this, index](LlmResult result, String response, String responseId)
        {
            onMessageReceived(index, result, response, responseId);
        };

        auto loggingCallback = [this, index](LlmApiLogEntry logEntry)
        {
            onApiLogReceived(index, logEntry);
        };

        // Send message using provider
        if (enableStreaming)
        {
            llmProvider->sendMessageWithHistoryStreaming(
                history,
                instructions,
                conversationId,
                streamingCallback,
                completionCallback,
                loggingCallback);
        }
        else
        {
            llmProvider->sendMessageWithHistory(
                history,
                instructions,
                conversationId,
                completionCallback,
                loggingCallback);
        }
    }

    TtsProvider* ChatView::getTTSProvider() const
    {
        SettingsService* settingsService = MOSAIC_SERVICE(SettingsService);
        if (settingsService == nullptr)
        {
            return nullptr;
        }

        String selectedTtsProvider = [&]()
        {
            if (auto* ss = MOSAIC_SERVICE(SettingsService))
                return ss->get<String>("Mosaic.AI.Chat/ttsProvider");
            return String();
        }();
        TypeId selectedTtsProviderId = TypeRegistry::get().getTypeIdFromName(selectedTtsProvider);
        if (!selectedTtsProviderId.isValid())
        {
            return nullptr;
        }

        // Recreate provider if selection changed or missing
        // Recreate provider if selection changed or missing
        if (!ttsProvider || cachedTtsProviderId != selectedTtsProviderId)
        {
            TtsProvider* newProviderRaw = TypeRegistry::get().createInstanceAs<TtsProvider>(selectedTtsProviderId);
            if (newProviderRaw)
            {
                ChatView* self = const_cast<ChatView*>(this);
                newProviderRaw->setPlaybackCompletionCallback([self]()
                                                              {
                                                                  self->currentlySpeakingMessageIndex = -1;
                                                                  self->speakingStartTime = 0.0;
                                                              });
                ttsProvider.reset(newProviderRaw);
                cachedTtsProviderId = selectedTtsProviderId;
            }
        }
        return ttsProvider.get();
    }

    LlmProvider* ChatView::getLlmProvider() const
    {
        SettingsService* settingsService = MOSAIC_SERVICE(SettingsService);
        if (settingsService == nullptr)
        {
            return nullptr;
        }

        // Use the session's locked provider type if available, otherwise fall back to current settings
        String selectedLlmProvider =
            providerLocked && !sessionProviderType.isEmpty()
                ? sessionProviderType
                : ([&]()
                   {
                       if (auto* ss = MOSAIC_SERVICE(SettingsService))
                           return ss->get<String>("Mosaic.AI.Chat/llmProvider");
                       return String();
                   })();

        TypeId selectedLlmProviderId = TypeRegistry::get().getTypeIdFromName(selectedLlmProvider);

        if (!selectedLlmProviderId.isValid())
        {
            return nullptr;
        }

        return TypeRegistry::get().createInstanceAs<LlmProvider>(selectedLlmProviderId);
    }

    void ChatView::speakText(String const& text, int messageIndex)
    {
        if (text.isEmpty())
        {
            return;
        }

        TtsProvider* tts = getTTSProvider();
        if (!tts)
        {
            return;
        }

        // Stop any currently playing speech
        stopSpeaking();

        // Get TTS settings from TtsSettingsStore
        TtsSynthesisParameters parameters;
        parameters.voice = TtsSettings::get().getVoice();
        parameters.language = TtsSettings::get().getLanguage();
        parameters.speakingRate = TtsSettings::get().getSpeed();
        parameters.pitchShiftSemiTones = TtsSettings::get().getPitchSemitones();

        // Mark this message as speaking and record start time
        currentlySpeakingMessageIndex = messageIndex;
        speakingStartTime = ImGui::GetTime();

        if (tts->canPlay())
        {
            tts->setPlaybackCompletionCallback([this]()
                                               {
                                                   currentlySpeakingMessageIndex = -1;
                                                   speakingStartTime = 0.0;
                                               });
            tts->play(text, parameters);
        }
    }

    void ChatView::stopSpeaking()
    {
        if (currentlySpeakingMessageIndex == -1)
        {
            return;
        }

        TtsProvider* tts = getTTSProvider();
        if (tts && tts->canPlay())
        {
            tts->stopPlay();
        }

        currentlySpeakingMessageIndex = -1;
        speakingStartTime = 0.0;
    }

    bool ChatView::isSpeaking() const
    {
        if (currentlySpeakingMessageIndex == -1)
        {
            return false;
        }

        TtsProvider* tts = getTTSProvider();
        if (tts && tts->canPlay())
        {
            return tts->isPlaying();
        }

        return false;
    }

    bool ChatView::isMessageSpeaking(int messageIndex) const
    {
        return currentlySpeakingMessageIndex == messageIndex && isSpeaking();
    }

    void ChatView::promptRenameSession(int sessionIndex)
    {
        if (!windowService)
            return;
        if (sessionIndex < 0 || sessionIndex >= sessionManager.getSessionCount())
            return;

        ChatSession const& sess = sessionManager.getSession(sessionIndex);
        UI::InputBoxOptions options;
        options.title = "Rename Chat";
        options.value = sess.title.isEmpty() ? String("New Chat") : sess.title;
        options.modal = true;

        auto thenable = windowService->showInputBox(options);
        thenable->onResolve([this, sessionIndex](String const& newName)
                            {
                                if (!newName.isEmpty() && sessionIndex >= 0 && sessionIndex < sessionManager.getSessionCount())
                                {
                                    sessionManager.renameSession(sessionIndex, newName);
                                    autoSaveSessions();
                                }
                            });
    }
}
