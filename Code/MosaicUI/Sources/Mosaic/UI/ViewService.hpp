#pragma once

#include "Mosaic/Core/CallbackManager.hpp"
#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/Result.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"
#include "Mosaic/Data/DataHandle.hpp"
#include "Mosaic/Data/DataSource.hpp"
#include "Mosaic/Services/Service.hpp"
#include "Mosaic/UI/IWindowService.hpp"
#include "Mosaic/UI/View.hpp"
#include "Mosaic/UI/ViewRegistry.hpp"

#include <functional>
#include <future>

#include <nlohmann/json.hpp>

namespace Mosaic
{
    class SelectionService;
}

namespace Mosaic::UI
{
    /// @brief Main window state for persistence
    struct WindowState final
    {
        int positionX = 100;
        int positionY = 100;
        int width = 1200;
        int height = 800;
        bool isMaximized = false;
        bool isFullScreen = false;
    };

    class ViewService final : public Service
    {
    private:
        ViewRegistry registry;
        HashMap<String, std::unique_ptr<View>> views;
        Vector<String> openViews;
        Vector<String> hiddenViews; // Views that are hidden but not destroyed
        String focusedViewId;
        String pendingFocusViewId;

        // Docking
        ImGuiID dockSpaceID = 0;
        bool dockingInitialized = false;
        ImGuiID centralDockNodeID = 0;

        // Callbacks using CallbackManager
        using ViewCallbackType = std::function<void(String const&)>;
        using ViewClosingCallbackType = std::function<bool(String const&)>;
        using FileSelectionCallbackType = std::function<void(String const& parentPath, String const& targetFileName)>;

        Delegate<void(String const&)> viewCreatedCallbacks;
        Delegate<void(String const&)> viewFinalizedCallbacks;
        Delegate<void(String const&)> viewOpenedCallbacks;
        ViewClosingCallbackType viewClosingCallback;
        Delegate<void(String const&)> viewClosedCallbacks;
        Delegate<void(String const&)> viewFocusedCallbacks;
        Delegate<void(String const&)> viewShownCallbacks;
        Delegate<void(String const&)> viewHiddenCallbacks;
        Delegate<void(String const& parentPath, String const& targetFileName)> fileSelectionCallbacks;

        // View ID generation
        int nextViewId = 1;

        // WindowService for dialogs and context menus
        IWindowService* windowService = nullptr;

        // Deferred view closing (to avoid crashes during rendering)
        String pendingCloseViewId;
        String pendingCloseOthersViewId;
        bool pendingCloseAllViews = false;

        bool initialized = false;
        bool deferredWindowStateLoad = false;
        bool pendingFullScreen = false;
        int fullscreenDelayFrames = 0;

        // ImGui docking ini state
        bool deferredImGuiIniLoad = false;
        bool hasLoadedImGuiIni = false;

        // Pending views to restore on startup (loaded from settings)
        Vector<String> pendingRestoreViewIds;

        // Persistent per-view state keyed by instance id
        HashMap<String, nlohmann::json> viewStates;

        // Frame timing managed at service level
        float lastDeltaTime = 0.0f;
        bool windowFocused = true;

        // Forward focused view selection changes to global selection service
        SelectionService* currentViewSelection = nullptr;
        CallbackHandle viewSelectionChangedCallbackHandle = INVALID_CALLBACK_HANDLE;

        // Track data handles for document views to use as default selection
        HashMap<String, Data::DataHandle> documentHandles;

        bool hideBackground = false;

        // Zen mode state
        enum class ZenMode
        {
            Off,
            ActiveGroup,
        };
        ZenMode zenMode = ZenMode::Off;
        HashMap<String, ImGuiID> viewDockIds;

        // Tabs that should render with a distinct style indicator
        HashSet<String> specialTabViewIds;

    public:
        ViewService() = default;
        ~ViewService() = default;

        // IService interface
        bool initialize() override;
        void finalize() override;
        bool isInitialized() const override
        {
            return initialized;
        }

        // Registry access
        ViewRegistry& getRegistry()
        {
            return registry;
        }

        ViewRegistry const& getRegistry() const
        {
            return registry;
        }

        // Zen mode control
        void enterZenMode();
        void exitZenMode();
        bool isZenMode() const
        {
            return zenMode != ZenMode::Off;
        }

        // View lifecycle
        String createView(String const& viewTypeId);

        bool closeView(String const& viewId);
        bool finalizeView(String const& viewId);
        void closeViewsByType(String const& viewTypeId);
        void finalizeViewsByType(String const& viewTypeId);

        // Enhanced close methods
        void closeCurrentView();
        void closeAllViews();

        // Explicit finalization methods
        void finalizeAllViews();
        void finalizeAllDocuments();

        // View visibility
        bool hideView(String const& viewId);
        bool showView(String const& viewId);

        View* getView(String const& viewId) const;
        Vector<View*> getAllViews() const;
        Vector<View*> getViewsByType(String const& viewTypeId) const;

        // View state
        void focusView(String const& viewId);
        View* getFocusedView() const;
        String const& getFocusedViewId() const;

        bool isViewOpen(String const& viewTypeId) const;
        String getFirstViewOfType(String const& viewTypeId) const;
        bool isViewHidden(String const& viewTypeId) const;
        String getFirstHiddenViewOfType(String const& viewTypeId) const;

        String createDocumentView(String const& location, Optional<String> const& instanceId = nilOption, Optional<String> const& requestedViewId = nilOption, Optional<String> const& requestedDecoderId = nilOption);

        Result<String, String> openResource(Data::ResourceLocation const& location, Optional<String> const& documentViewId = nilOption, Optional<String> const& decoderId = nilOption, Optional<String> const& instanceId = nilOption);
        std::future<Result<String, String>> openResourceAsync(Data::ResourceLocation const& location, Optional<String> const& documentViewId = nilOption, Optional<String> const& decoderId = nilOption, Optional<String> const& instanceId = nilOption);

        bool refreshFocusedView();

        // File operations
        struct EnclosingFolderResult
        {
            String viewId;
            String targetFileName;
        };
        EnclosingFolderResult showInEnclosingFolder(String const& filePath);

        // Document support
        bool hasMultipleProvidersForFile(String const& path) const;

        // Rendering and updates
        void setupDocking(ImVec2 const& position, ImVec2 const& size);
        void renderViews();
        void update();

        // Docking layout
        void resetDockingLayout();

        // Docking persistence
        bool saveDockingLayout();
        bool loadDockingLayout();

        // Per-view state persistence
        bool saveViewStates();
        bool loadViewStates();
        void registerViewState(String const& instanceId, View* view);

        // Window state persistence (separate from docking)
        bool saveWindowState();
        bool loadWindowState();

        // New CallbackManager-based API
        CallbackHandle onViewCreatedCallback(ViewCallbackType callback);
        CallbackHandle onViewFinalizedCallback(ViewCallbackType callback);
        CallbackHandle onViewOpenedCallback(ViewCallbackType callback);
        CallbackHandle onViewClosingCallback(ViewClosingCallbackType callback);
        CallbackHandle onViewClosedCallback(ViewCallbackType callback);
        CallbackHandle onViewFocusedCallback(ViewCallbackType callback);
        CallbackHandle onViewShownCallback(ViewCallbackType callback);
        CallbackHandle onViewHiddenCallback(ViewCallbackType callback);
        CallbackHandle onFileSelectionCallback(FileSelectionCallbackType callback);
        void removeCallback(CallbackHandle handle);

        // View registry callbacks
        void setToolViewRegisteredCallback(std::function<void(ToolViewInfo const&)> callback);
        void setToolViewUnregisteredCallback(std::function<void(String const&)> callback);

        // High-level view type operations
        void openView(String const& viewTypeId);
        void openViewWith(String const& viewTypeId, String const& context);
        void closeViewByType(String const& viewTypeId);
        void hideViewByType(String const& viewTypeId);
        void toggleView(String const& viewTypeId);
        void closeCurrentDocument();
        void closeAllDocuments();
        void closeOtherViews(String const& exceptViewId);

        // Utility
        String generateViewId(String const& viewTypeId);

        // Allow adding externally constructed views (e.g., forcing a specific document provider)
        String addExternalView(std::unique_ptr<View> view);

        // Frame timing API
        float getDeltaTime() const
        {
            return lastDeltaTime;
        }

        bool getHideBackground() const
        {
            return hideBackground;
        }

        void setHideBackground(bool hide)
        {
            hideBackground = hide;
        }

        void setWindowFocused(bool focused);

        // Special tab styling API
        void setSpecialTabEnabled(String const& viewId, bool enabled);
        bool isSpecialTabEnabled(String const& viewId) const;

    private:
        void initializeDockingLayout();

        void onViewClosed(String const& viewId);
        void updateFocusedView();
        void updateSelectionForwarding(View* view);
        void syncGlobalSelectionFromView(View* view);
        void syncGlobalSelectionFromView(View* view, Vector<SelectionItem> const& items);

        String attachOpenedDocumentView(
            std::unique_ptr<View> view,
            DocumentViewInfo const& info,
            String const& target,
            String const& instanceId,
            Data::DataHandle const& handle,
            String const& providerId);

        bool hasDefaultToolViews() const;
        void createDefaultToolViews();

        void renderTabContextMenu(String const& viewId);

        String createViewWithId(String const& viewTypeId, String const& instanceId);
        void updateNextViewIdFromIds(Vector<String> const& ids);
        void bumpNextViewIdFromId(String const& id);

        // Window state management
        WindowState captureWindowState();
        void applyWindowState(WindowState const& state);
    };
}
