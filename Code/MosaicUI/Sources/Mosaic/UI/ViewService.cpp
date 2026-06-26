#include "Mosaic/UI/ViewService.hpp"

#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Core/Vector.hpp"
#include "Mosaic/Data/ArchiveDecoder.hpp"
#include "Mosaic/Data/DataService.hpp"
#include "Mosaic/Network/HttpClient.hpp"
#include "Mosaic/Network/Url.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/HistoryService.hpp"
#include "Mosaic/Services/NotificationService.hpp"
#include "Mosaic/Services/SelectionService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/Services/ViewSettingsService.hpp"
#include "Mosaic/Storage/FileStream.hpp"
#include "Mosaic/Storage/FileUtilities.hpp"
#include "Mosaic/Storage/TextUtilities.hpp"
#include "Mosaic/UI/DocumentView.hpp"
#include "Mosaic/UI/ViewType.hpp"
#include "Mosaic/UI/VisualService.hpp"

#include <atomic>
#include <sstream>
#include <thread>

#include <nlohmann/json.hpp>

namespace Mosaic::UI
{
    namespace
    {
        void removeOrphanedViews(SettingsService* settingsService, HashSet<String> const& keep)
        {
            if (settingsService == nullptr)
            {
                return;
            }

            auto const& data = settingsService->data();
            nlohmann::json::json_pointer viewsPtr("/ui/views");
            if (data.contains(viewsPtr))
            {
                nlohmann::json const& viewsObj = data.at(viewsPtr);
                if (viewsObj.is_object())
                {
                    Vector<String> keysToRemove;
                    keysToRemove.reserve(viewsObj.size());

                    for (auto const& [key, value] : viewsObj.items())
                    {
                        (void)value;
                        if (keep.find(key) == keep.end())
                        {
                            keysToRemove.emplaceLast(key);
                        }
                    }

                    for (String const& key : keysToRemove)
                    {
                        settingsService->remove(SettingsPath(String("ui/views/") + key));
                    }
                }
            }
        }
    }

    bool ViewService::initialize()
    {
        if (initialized)
        {
            return true;
        }

        windowService = ServiceContainer::get().tryGetService<IWindowService>();
        auto settingsService = ServiceContainer::get().tryGetService<ViewSettingsService>()->getStore();

        settingsService->registerSetting(SettingsPath("ui/docking/views"));
        settingsService->registerSetting(SettingsPath("ui/docking/imgui"));

        settingsService->registerSetting(SettingsPath("ui/window/positionX"), 100);
        settingsService->registerSetting(SettingsPath("ui/window/positionY"), 100);
        settingsService->registerSetting(SettingsPath("ui/window/width"), 1200);
        settingsService->registerSetting(SettingsPath("ui/window/height"), 800);
        settingsService->registerSetting(SettingsPath("ui/window/isMaximized"), false);
        settingsService->registerSetting(SettingsPath("ui/window/isFullScreen"), false);

        loadDockingLayout();

        // Defer window state loading until first render to ensure native window is ready
        deferredWindowStateLoad = true;

        initialized = true;
        return true;
    }

    void ViewService::finalize()
    {
        if (!initialized)
        {
            return;
        }

        saveDockingLayout();

        // Treat hidden tool views as finalized for persistence on app shutdown
        if (auto* settingsService = ServiceContainer::get().tryGetService<SettingsService>())
        {
            for (String const& viewId : hiddenViews)
            {
                View* view = getView(viewId);
                if (view != nullptr && view->getCategory() == ViewCategory::Tool)
                {
                    settingsService->remove(SettingsPath(String("ui/views/.") + viewId));
                }
            }
        }

        saveViewStates();
        saveWindowState();

        // Finalize callback managers
        viewCreatedCallbacks.finalize();
        viewFinalizedCallbacks.finalize();
        viewOpenedCallbacks.finalize();
        viewClosingCallback = nullptr;
        viewClosedCallbacks.finalize();
        viewFocusedCallbacks.finalize();
        viewHiddenCallbacks.finalize();
        viewShownCallbacks.finalize();
        fileSelectionCallbacks.finalize();

        views.removeAll();
        openViews.removeAll();
        focusedViewId.removeAll();
        initialized = false;
    }

    String ViewService::createView(String const& viewTypeId)
    {
        std::unique_ptr<View> view = registry.createToolView(viewTypeId);
        if (view == nullptr)
        {
            MOSAIC_LOG_ERROR("ViewService", "Failed to create tool view of type: {}", viewTypeId);
            return "";
        }

        // Generate unique instance ID
        String const instanceId = generateViewId(viewTypeId);

        // Get ToolViewInfo for setup
        ToolViewInfo const* toolInfo = registry.getToolView(viewTypeId);

        if (toolInfo == nullptr)
        {
            MOSAIC_LOG_ERROR("ViewService", "Failed to get ToolViewInfo for: {}", viewTypeId);
            return "";
        }

        // Setup the tool view directly with tool info
        view->setupToolView(instanceId, *toolInfo);

        // Prepare settings path and let the view register and load using SettingsService
        auto* viewSettingsService = ServiceContainer::get().tryGetService<ViewSettingsService>();
        if (viewSettingsService != nullptr)
        {
            SettingsService* settingsService = viewSettingsService->getStore();
            if (settingsService != nullptr)
            {
                ViewSettings viewSettings(settingsService, String("ui/views/") + instanceId + "/");
                view->registerViewSettings(viewSettings);
                view->loadViewState(viewSettings);
            }
        }

        if (!view->initialize())
        {
            MOSAIC_LOG_ERROR("ViewService", "Failed to initialize view of type: {}", viewTypeId);
            return "";
        }

        // Add to our collections
        views[instanceId] = std::move(view);
        openViews.append(instanceId);

        // Notify callback
        viewCreatedCallbacks.trigger(instanceId);
        viewOpenedCallbacks.trigger(instanceId);

        return instanceId;
    }

    String ViewService::createDocumentView(String const& location, Optional<String> const& instanceId, Optional<String> const& requestedViewId, Optional<String> const& requestedDecoderId)
    {
        Data::ResourceLocation resourceLocation;
        resourceLocation.kind = Data::ResourceKind::File;
        resourceLocation.value = Data::FileLocation{location};

        auto result = openResource(resourceLocation,
                                   requestedViewId,
                                   requestedDecoderId,
                                   instanceId);

        if (result.isError())
        {
            MOSAIC_LOG_ERROR("ViewService", "Failed to open document: {}", result.getError());
            return "";
        }

        return result.getValue();
    }

    Result<String, String> ViewService::openResource(Data::ResourceLocation const& location, Optional<String> const& documentViewId, Optional<String> const& decoderId, Optional<String> const& instanceId)
    {
        String target = "";
        if (location.kind == Data::ResourceKind::File)
        {
            auto const& fileLocation = std::get<Data::FileLocation>(location.value);
            target = Path(fileLocation.absolutePath).lexicallyNormal().string();
        }
        else if (location.kind == Data::ResourceKind::Url)
        {
            auto const& urlLocation = std::get<Data::UrlLocation>(location.value);
            target = urlLocation.url;
        }
        else if (location.kind == Data::ResourceKind::Archive)
        {
            auto const& archiveLocation = std::get<Data::ArchiveLocation>(location.value);
            target = archiveLocation.entryPath;
        }

        for (auto const& [id, view] : views)
        {
            if (view == nullptr)
            {
                continue;
            }

            if (DocumentView* document = dynamic_cast<DocumentView*>(view.get()))
            {
                String const openLoc = Path(document->getPath()).lexicallyNormal().string();

                if (openLoc == target)
                {
                    focusView(id);
                    return Result<String, String>(id);
                }
            }
        }

        auto& dataService = getService<Data::DataService>();

        auto resourceResult = dataService.openResource(location, decoderId);

        if (resourceResult.isError())
        {
            Data::DataServiceError const error = resourceResult.getError();

            if (error == Data::DataServiceError::NoCompatibleDecoder)
            {
                SharedPtr<Stream> stream;

                if (location.kind == Data::ResourceKind::File)
                {
                    auto const& fileLocation = std::get<Data::FileLocation>(location.value);
                    String const filePath = fileLocation.absolutePath;

                    String const extension = Path(filePath).extension();
                    auto const registeredDecoders = dataService.getDecodersForExtension(Data::FileExtension{extension});

                    if (!registeredDecoders.isEmpty())
                    {
                        return makeError<String>(Data::dataServiceErrorToString(error));
                    }

                    auto fs = makeShared<FileStream>();
                    if (fs->open(filePath, FileMode::Read))
                    {
                        stream = fs;
                    }
                }
                else if (location.kind == Data::ResourceKind::Archive)
                {
                    auto const& archiveLocation = std::get<Data::ArchiveLocation>(location.value);
                    auto decoderOption = dataService.getResourceDecoder(archiveLocation.baseResourceId);
                    if (decoderOption.hasValue())
                    {
                        if (ArchiveDecoder* archiveDecoder = dynamic_cast<ArchiveDecoder*>(decoderOption.getValue()))
                        {
                            Data::DataSource entry = archiveDecoder->getEntry(archiveLocation.entryPath);
                            stream = entry.stream;
                        }
                    }
                }

                if (stream != nullptr)
                {
                    Vector<uint8> sample;
                    usize const sampleSize = 8192;
                    sample.resize(sampleSize);

                    usize const bytesRead = stream->read(sample.asMutablePointer(), sampleSize);
                    sample.resize(bytesRead);

                    String fallbackDecoderId;
                    String fallbackDocumentViewId;

                    if (TextUtilities::isPrintableText(sample.asPointer(), sample.getCount(), sampleSize))
                    {
                        fallbackDecoderId = "decoder.text";
                        fallbackDocumentViewId = "document.text";
                    }
                    else
                    {
                        fallbackDecoderId = "decoder.binary";
                        fallbackDocumentViewId = "document.hex";
                    }

                    return openResource(location, fallbackDocumentViewId, fallbackDecoderId, instanceId);
                }
            }

            return makeError<String>(Data::dataServiceErrorToString(error));
        }

        Data::DataService::ResourceId const resourceId = resourceResult.getValue();

        auto decoderOption = dataService.getResourceDecoder(resourceId);
        if (!decoderOption.hasValue())
        {
            dataService.closeResource(resourceId);
            return makeError<String>("Failed to get decoder for resource");
        }

        Data::Decoder* decoder = decoderOption.getValue();

        TypeId const typeId = decoder->getTypeId();

        auto decoderIdOption = dataService.getResourceDecoderId(resourceId);
        String actualDecoderId = decoderIdOption.hasValue() ? decoderIdOption.getValue() : String();

        String selectedDocViewId;
        if (documentViewId.hasValue() && !documentViewId.getValue().isEmpty())
        {
            selectedDocViewId = documentViewId.getValue();
        }
        else
        {
            auto documentViews = registry.getDocumentViewsForType(typeId);
            if (documentViews.isEmpty())
            {
                dataService.closeResource(resourceId);
                return makeError<String>("No document view found for type");
            }

            selectedDocViewId = documentViews.front().id;
        }

        DocumentViewInfo const* info = registry.getDocumentView(selectedDocViewId);
        if (info == nullptr)
        {
            dataService.closeResource(resourceId);
            return makeError<String>(String("Document view not found: ") + selectedDocViewId);
        }

        std::unique_ptr<View> view = registry.createDocumentView(selectedDocViewId);
        if (view == nullptr)
        {
            dataService.closeResource(resourceId);
            return makeError<String>("Failed to create document view");
        }

        String newId = !instanceId.hasValue() ? generateViewId(selectedDocViewId) : instanceId.getValue();
        view->setupDocumentView(newId, *info);

        if (DocumentView* docView = dynamic_cast<DocumentView*>(view.get()))
        {
            docView->setPath(target);
            docView->setResourceId(resourceId);

            if (!target.isEmpty())
            {
                String fileName = Path(target).filename().stdString();
                if (!fileName.isEmpty())
                {
                    view->setTitle(fileName);
                }
            }
        }

        if (!view->initialize())
        {
            dataService.closeResource(resourceId);
            return makeError<String>("Failed to initialize document view");
        }

        if (DocumentView* docView = dynamic_cast<DocumentView*>(view.get()))
        {
            if (!docView->load())
            {
                dataService.closeResource(resourceId);
                return makeError<String>("Failed to load document view");
            }
        }

        if (auto* viewSettingsService = ServiceContainer::get().tryGetService<ViewSettingsService>())
        {
            SettingsService* settingsService = viewSettingsService->getStore();
            if (settingsService != nullptr)
            {
                ViewSettings viewSettings(settingsService, String("ui/views/") + newId + "/");
                view->registerViewSettings(viewSettings);
                view->loadViewState(viewSettings);

                viewSettings.registerKey<String>("document/documentViewId", String());
                viewSettings.registerKey<String>("document/decoderId", String());
                viewSettings.registerKey<int>("document/locationKind", 0);
                viewSettings.registerKey<String>("document/location", String());
                viewSettings.set<String>("document/documentViewId", selectedDocViewId);

                if (!actualDecoderId.isEmpty())
                {
                    viewSettings.set<String>("document/decoderId", actualDecoderId);
                }

                viewSettings.set<int>("document/locationKind", static_cast<int>(location.kind));

                if (location.kind == Data::ResourceKind::File)
                {
                    auto const& fileLocation = std::get<Data::FileLocation>(location.value);
                    viewSettings.set<String>("document/location", fileLocation.absolutePath);
                }
                else if (location.kind == Data::ResourceKind::Url)
                {
                    auto const& urlLocation = std::get<Data::UrlLocation>(location.value);
                    viewSettings.set<String>("document/location", urlLocation.url);
                }
                else if (location.kind == Data::ResourceKind::Archive)
                {
                    auto const& archiveLocation = std::get<Data::ArchiveLocation>(location.value);
                    viewSettings.registerKey<uint64>("document/archiveBaseResourceId", 0);
                    viewSettings.set<uint64>("document/archiveBaseResourceId", archiveLocation.baseResourceId);
                    viewSettings.set<String>("document/location", archiveLocation.entryPath);
                }

                settingsService->save();
            }
        }

        String const vid = view->getId();
        views[vid] = std::move(view);
        openViews.append(vid);
        viewCreatedCallbacks.trigger(vid);

        if (auto* historyService = ServiceContainer::get().tryGetService<HistoryService>())
        {
            historyService->addEntry(location,
                                     actualDecoderId,
                                     selectedDocViewId);
        }

        return Result<String, String>(vid);
    }

    std::future<Result<String, String>> ViewService::openResourceAsync(Data::ResourceLocation const& location, Optional<String> const& documentViewId, Optional<String> const& decoderId, Optional<String> const& instanceId)
    {
        return std::async(
            std::launch::async,
            [this, location, documentViewId, decoderId, instanceId]()
            {
                return openResource(location, documentViewId, decoderId, instanceId);
            });
    }

    bool ViewService::refreshFocusedView()
    {
        View* focused = getFocusedView();
        if (focused == nullptr)
        {
            return false;
        }
        // Allow views to handle refresh themselves
        if (focused->refresh())
        {
            return true;
        }

        auto* doc = dynamic_cast<DocumentView*>(focused);
        if (doc == nullptr)
        {
            return false;
        }

        String const target = Path(doc->getPath()).lexicallyNormal().string();

        auto& dataService = getService<Data::DataService>();

        Data::DataService::ResourceId const oldResourceId = doc->getResourceId();

        if (oldResourceId != 0)
        {
            dataService.closeResource(oldResourceId);
        }

        Data::ResourceLocation location;
        location.kind = Data::ResourceKind::File;
        location.value = Data::FileLocation{target};

        auto resourceResult = dataService.openResource(location, nilOption);
        if (resourceResult.isError())
        {
            MOSAIC_LOG_ERROR("ViewService", "Failed to open resource for refresh: {}", target);
            return false;
        }

        Data::DataService::ResourceId const newResourceId = resourceResult.getValue();
        doc->setResourceId(newResourceId);

        bool const ok = doc->load();
        if (!ok)
        {
            MOSAIC_LOG_ERROR("ViewService", "View failed to refresh for file: {}", target);
            dataService.closeResource(newResourceId);
            return false;
        }

        return true;
    }

    ViewService::EnclosingFolderResult ViewService::showInEnclosingFolder(String const& filePath)
    {
        // Determine parent directory and target filename
        Path path(filePath);
        String parentPath = path.parentPath().string();
        String targetFileName = path.filename();

        if (parentPath.isEmpty())
        {
            return {"", ""};
        }

        fileSelectionCallbacks.trigger(parentPath, targetFileName);

        String viewId = createDocumentView(parentPath);
        return {viewId, targetFileName};
    }

    bool ViewService::hasMultipleProvidersForFile(String const& path) const
    {
        return registry.getDocumentViewsForFile(path).getCount() > 1;
    }

    bool ViewService::closeView(String const& viewId)
    {
        auto const viewIt = views.find(viewId);
        if (viewIt == views.end())
        {
            return false;
        }

        View* view = viewIt->second.get();
        if (view == nullptr)
        {
            return false;
        }

        // Check if view can close
        if (!view->canClose())
        {
            return false;
        }

        // Decide whether to hide or finalize
        ViewCategory category = view->getCategory();
        if (category == ViewCategory::Tool)
        {
            // Respect tool view CloseAction
            return (view->getCloseAction() == CloseAction::Close)
                     ? finalizeView(viewId)
                     : hideView(viewId);
        }

        return finalizeView(viewId);
    }

    bool ViewService::finalizeView(String const& viewId)
    {
        auto const viewIt = views.find(viewId);
        if (viewIt == views.end())
        {
            return false;
        }

        View* view = viewIt->second.get();
        if (view == nullptr)
        {
            return false;
        }

        // Check if view can close
        if (!view->canClose())
        {
            return false;
        }

        // Ask callback if we should close
        if (viewClosingCallback && !viewClosingCallback(viewId))
        {
            return false; // Callback prevented closing
        }

        // Deactivate before finalizing
        try
        {
            view->onDeactivate();
        }
        catch (...)
        {
        }

        // Finalize the view safely
        try
        {
            view->finalize();
        }
        catch (std::exception const& e)
        {
            MOSAIC_LOG_ERROR("ViewService", "Error during view finalization: {}", e.what());
        }
        catch (...)
        {
            MOSAIC_LOG_ERROR("ViewService", "Unknown error during view finalization");
        }

        // Remove persisted settings for this view
        if (auto* viewSettingsService = ServiceContainer::get().tryGetService<ViewSettingsService>())
        {
            SettingsService* settingsService = viewSettingsService->getStore();
            if (settingsService != nullptr)
            {
                settingsService->remove(SettingsPath(String("ui/views/") + viewId));
            }
        }

        // Remove from collections
        specialTabViewIds.remove(viewId);
        documentHandles.remove(viewId);
        views.remove(viewIt);

        auto const openIter = std::find(openViews.begin(), openViews.end(), viewId);
        if (openIter != openViews.end())
        {
            openViews.removeAt(openIter);
        }

        // Also remove from hidden views if present
        auto const hiddenIt = std::find(hiddenViews.begin(), hiddenViews.end(), viewId);
        if (hiddenIt != hiddenViews.end())
        {
            hiddenViews.removeAt(hiddenIt);
        }

        // Update focused view if necessary
        if (focusedViewId == viewId)
        {
            updateFocusedView();
        }

        // Notify specific finalized callbacks
        viewFinalizedCallbacks.trigger(viewId);

        // Notify general close callbacks (also handles focus updates)
        onViewClosed(viewId);
        return true;
    }

    void ViewService::closeViewsByType(String const& viewTypeId)
    {
        Vector<String> viewsToClose;

        for (auto const& [id, view] : views)
        {
            if (view != nullptr && view->getViewTypeId() == viewTypeId)
            {
                viewsToClose.append(id);
            }
        }

        for (String const& viewId : viewsToClose)
        {
            closeView(viewId);
        }
    }

    bool ViewService::showView(String const& viewId)
    {
        auto const viewIt = views.find(viewId);
        if (viewIt == views.end())
        {
            return false;
        }

        View* view = viewIt->second.get();
        if (view == nullptr)
        {
            return false;
        }

        // Remove from hidden views list
        auto const hiddenIt = std::find(hiddenViews.begin(), hiddenViews.end(), viewId);
        if (hiddenIt != hiddenViews.end())
        {
            hiddenViews.removeAt(hiddenIt);
        }

        // Add to open views list if not already there
        auto const openIter = std::find(openViews.begin(), openViews.end(), viewId);
        if (openIter == openViews.end())
        {
            openViews.append(viewId);
        }

        // Set view as visible
        view->setVisible(true);

        // Deactivate previously focused view if different
        if (!focusedViewId.isEmpty() && focusedViewId != viewId)
        {
            if (View* currentView = getView(focusedViewId))
            {
                try
                {
                    currentView->onDeactivate();
                }
                catch (...)
                {
                }
            }
        }

        // Mark as focused and activate
        focusedViewId = viewId;
        try
        {
            view->onActivate();
        }
        catch (...)
        {
        }

        // Ensure ImGui focuses the window next frame
        focusView(viewId);

        viewOpenedCallbacks.trigger(viewId);
        viewShownCallbacks.trigger(viewId);

        return true;
    }

    bool ViewService::hideView(String const& viewId)
    {
        auto const viewIt = views.find(viewId);
        if (viewIt == views.end())
        {
            return false;
        }

        View* view = viewIt->second.get();
        if (view == nullptr)
        {
            return false;
        }

        // Deactivate when hiding
        try
        {
            view->onDeactivate();
        }
        catch (...)
        {
        }

        // Remove from open views list
        auto const openIter = std::find(openViews.begin(), openViews.end(), viewId);
        if (openIter != openViews.end())
        {
            openViews.removeAt(openIter);
        }

        // Add to hidden views list if not already there
        auto const hiddenIt = std::find(hiddenViews.begin(), hiddenViews.end(), viewId);
        if (hiddenIt == hiddenViews.end())
        {
            hiddenViews.append(viewId);
        }

        // Set view as not visible
        view->setVisible(false);

        viewHiddenCallbacks.trigger(viewId);
        viewClosedCallbacks.trigger(viewId);

        // Update focused view if necessary
        if (focusedViewId == viewId)
        {
            updateFocusedView();
        }

        return true;
    }

    View* ViewService::getView(String const& viewId) const
    {
        auto const iter = views.find(viewId);
        return (iter != views.end()) ? iter->second.get() : nullptr;
    }

    Vector<View*> ViewService::getAllViews() const
    {
        Vector<View*> result;
        result.reserve(views.getCount());

        for (auto const& [id, view] : views)
        {
            if (view != nullptr)
            {
                result.append(view.get());
            }
        }

        return result;
    }

    Vector<View*> ViewService::getViewsByType(String const& viewTypeId) const
    {
        Vector<View*> result;

        for (auto const& [id, view] : views)
        {
            if (view != nullptr && StringView(view->getViewTypeId()) == viewTypeId)
            {
                result.append(view.get());
            }
        }

        return result;
    }

    void ViewService::focusView(String const& viewId)
    {
        auto const iter = views.find(viewId);
        if (iter == views.end() || iter->second == nullptr)
        {
            return;
        }

        pendingFocusViewId = viewId;
    }

    View* ViewService::getFocusedView() const
    {
        return getView(focusedViewId);
    }

    String const& ViewService::getFocusedViewId() const
    {
        return focusedViewId;
    }

    bool ViewService::isViewOpen(String const& viewTypeId) const
    {
        for (String const& openViewID : openViews)
        {
            auto const iter = views.find(openViewID);
            if (iter != views.end() && iter->second != nullptr && StringView(iter->second->getViewTypeId()) == viewTypeId)
            {
                return true;
            }
        }

        return false;
    }

    String ViewService::getFirstViewOfType(String const& viewTypeId) const
    {
        for (String const& openViewID : openViews)
        {
            auto const iter = views.find(openViewID);
            if (iter != views.end() && iter->second != nullptr && StringView(iter->second->getViewTypeId()) == viewTypeId)
            {
                return openViewID;
            }
        }

        return "";
    }

    bool ViewService::isViewHidden(String const& viewTypeId) const
    {
        for (String const& hiddenViewID : hiddenViews)
        {
            auto const iter = views.find(hiddenViewID);
            if (iter != views.end() && iter->second != nullptr && iter->second->getViewTypeId() == viewTypeId)
            {
                return true;
            }
        }

        return false;
    }

    String ViewService::getFirstHiddenViewOfType(String const& viewTypeId) const
    {
        for (String const& hiddenViewID : hiddenViews)
        {
            auto const iter = views.find(hiddenViewID);
            if (iter != views.end() && iter->second != nullptr && iter->second->getViewTypeId() == viewTypeId)
            {
                return hiddenViewID;
            }
        }

        return "";
    }

    void ViewService::setupDocking(ImVec2 const& position, ImVec2 const& size)
    {
        if (deferredImGuiIniLoad)
        {
            auto* settingsService = Mosaic::getService<ViewSettingsService>().getStore();

            String iniData = settingsService->get<String>("ui/docking/imgui");
            if (!iniData.isEmpty())
            {
                ImGui::LoadIniSettingsFromMemory(iniData.asPointer(), iniData.getCount());
                hasLoadedImGuiIni = true;
            }

            deferredImGuiIniLoad = false;
        }

        ImGui::WindowFlags windowFlags = ImGui::WindowFlags::NoDocking |
                                         ImGui::WindowFlags::NoTitleBar |
                                         ImGui::WindowFlags::NoCollapse |
                                         ImGui::WindowFlags::NoResize |
                                         ImGui::WindowFlags::NoMove |
                                         ImGui::WindowFlags::NoBringToFrontOnFocus |
                                         ImGui::WindowFlags::NoNavFocus;

        if (getHideBackground())
        {
            windowFlags |= ImGui::WindowFlags::NoBackground;
        }

        ImGui::setNextWindowPos(position);
        ImGui::setNextWindowSize(size);

        ImGui::pushStyleVar(ImGui::StyleVar::WindowRounding, 0.0f);
        ImGui::pushStyleVar(ImGui::StyleVar::WindowBorderSize, 0.0f);
        ImGui::pushStyleVar(ImGui::StyleVar::WindowPadding, ImVec2(0.0f, 0.0f));

        if (ImGui::begin("DockingMainWindow", nullptr, windowFlags))
        {
            ImGui::popStyleVar(3);

            dockSpaceID = ImGui::getID("MainDockSpace");

            // Create dockspace
            ImGuiDockNodeFlags dockFlags = ImGuiDockNodeFlags_NoWindowMenuButton | ImGuiDockNodeFlags_NoCloseButton;

            if (getHideBackground())
            {
                dockFlags |= ImGuiDockNodeFlags_PassthruCentralNode;
            }

            ImGui::DockSpace(dockSpaceID, ImVec2(0.0f, 0.0f), dockFlags);

            ImVec2 pos = ImGui::GetWindowPos();
            ImVec2 size = ImGui::GetWindowSize();
            if (ImGuiDockNode* central = ImGui::dockBuilderGetCentralNode(dockSpaceID))
            {
                // Prefer exact central node rectangle when available
                pos = central->Pos;
                size = central->Size;
                centralDockNodeID = central->ID;
            }

            auto visualService = tryGetService<VisualService>();
            if (visualService != nullptr)
            {
                visualService->update(size);
                visualService->renderBackground(pos, size);
            }

            if (!dockingInitialized)
            {
                initializeDockingLayout();
            }
        }
        else
        {
            ImGui::popStyleVar(3);
        }
        ImGui::end();
    }

    void ViewService::renderViews()
    {
        // Apply deferred window state loading after first render to ensure native window is ready
        if (deferredWindowStateLoad)
        {
            deferredWindowStateLoad = false;
            loadWindowState();
        }

        // Handle delayed fullscreen application
        if (pendingFullScreen && fullscreenDelayFrames > 0)
        {
            fullscreenDelayFrames--;

            if (fullscreenDelayFrames <= 0)
            {
                auto& systemService = Mosaic::getService<SystemService>();

                if (!systemService.isFullScreen())
                {
                    systemService.toggleFullScreen();
                    MOSAIC_LOG_DEBUG("ViewService", "Applied delayed fullscreen mode");
                }

                pendingFullScreen = false;
            }
        }

        for (String const& viewId : openViews)
        {
            auto const iter = views.find(viewId);
            if (iter == views.end() || iter->second == nullptr)
            {
                continue;
            }

            View* view = iter->second.get();
            if (!view->isVisible())
            {
                continue;
            }

            bool isOpen = true;
            String windowName = view->getImGuiText();

            // Apply any pending focus request at the start of frame with delay
            bool shouldApplyFocus = false;
            if (!pendingFocusViewId.isEmpty() && viewId == pendingFocusViewId)
            {
                shouldApplyFocus = true;
                ImGui::setNextWindowFocus();
            }

            // Default-dock new windows into the central node except while restoring from ini
            // During initial restore, ImGui settings drive placement; afterwards we default-dock.
            bool const isRestoringFromIni = hasLoadedImGuiIni;
            if (!isRestoringFromIni && centralDockNodeID != 0 && !ImGui::findWindowByName(windowName))
            {
                ImGui::setNextWindowDockID(centralDockNodeID);
            }

            if (zenMode != ZenMode::Off && !focusedViewId.isEmpty() && viewId != focusedViewId)
            {
                continue;
            }

            // Apply special tab indicator: dot + subtle highlight
            ImGui::WindowFlags windowFlags = ImGui::WindowFlags::None;
            bool const isSpecialTab = (specialTabViewIds.find(viewId) != specialTabViewIds.end());
            if (isSpecialTab)
            {
                windowFlags |= ImGui::WindowFlags::UnsavedDocument;
            }

            bool pushedSpecialStyle = false;
            if (isSpecialTab)
            {
                ImVec4 tab = ImGui::getStyleColorVec4(ImGui::Color::Tab);
                ImVec4 tabHovered = ImGui::getStyleColorVec4(ImGui::Color::TabHovered);
                ImVec4 tabActive = ImGui::getStyleColorVec4(ImGui::Color::TabActive);
                auto brighten = [](ImVec4 c)
                {
                    c.x = std::min(c.x + 0.08f, 1.0f);
                    c.y = std::min(c.y + 0.08f, 1.0f);
                    c.z = std::min(c.z + 0.10f, 1.0f);
                    return c;
                };

                ImGui::pushStyleColor(ImGui::Color::Tab, brighten(tab));
                ImGui::pushStyleColor(ImGui::Color::TabHovered, brighten(tabHovered));
                ImGui::pushStyleColor(ImGui::Color::TabActive, brighten(tabActive));
                pushedSpecialStyle = true;
            }

            if (ImGui::begin(windowName, &isOpen, windowFlags))
            {
                viewDockIds[viewId] = ImGui::GetWindowDockID();

                // Bring tab to front if this was the pending focus view and delay has expired
                if (shouldApplyFocus)
                {
                    ImGui::setWindowFocus();
                    ImGui::focusWindow(ImGui::getCurrentWindow());
                }

                // Update focusedViewId based on ImGui actual focus state
                if (ImGui::isWindowFocused(ImGui::FocusedFlags::RootAndChildWindows))
                {
                    if (focusedViewId != viewId)
                    {
                        // Defocus previous
                        if (!focusedViewId.isEmpty())
                        {
                            if (View* currentView = getView(focusedViewId))
                            {
                                currentView->onDeactivate();
                            }
                        }

                        focusedViewId = viewId;

                        if (View* newView = getView(focusedViewId))
                        {
                            newView->onActivate();
                        }

                        // Centralize selection sync and forwarding for this focus path
                        syncGlobalSelectionFromView(getView(focusedViewId));
                        viewFocusedCallbacks.trigger(viewId);
                    }
                }

                if (shouldApplyFocus)
                {
                    pendingFocusViewId.removeAll();
                }

                renderTabContextMenu(viewId);

                view->render();
            }

            ImGui::end();

            if (pushedSpecialStyle)
            {
                ImGui::popStyleColor(3);
            }

            if (!isOpen)
            {
                // Always use closeView for X button clicks - it will intelligently decide hide viewSettings finalize
                closeView(viewId);
            }
        }

        // Process deferred close operations after rendering loop, like ChatView does
        if (!pendingCloseViewId.isEmpty())
        {
            closeView(pendingCloseViewId);
            pendingCloseViewId.removeAll();
        }

        if (!pendingCloseOthersViewId.isEmpty())
        {
            closeOtherViews(pendingCloseOthersViewId);
            pendingCloseOthersViewId.removeAll();
        }

        if (pendingCloseAllViews)
        {
            Vector<String> viewsToClose = openViews;

            for (String const& viewId : viewsToClose)
            {
                closeView(viewId);
            }
            pendingCloseAllViews = false;
        }

        hasLoadedImGuiIni = false;
    }

    void ViewService::setSpecialTabEnabled(String const& viewId, bool enabled)
    {
        if (enabled)
        {
            specialTabViewIds.insert(viewId);
        }
        else
        {
            specialTabViewIds.remove(viewId);
        }
    }

    bool ViewService::isSpecialTabEnabled(String const& viewId) const
    {
        return specialTabViewIds.find(viewId) != specialTabViewIds.end();
    }

    void ViewService::enterZenMode()
    {
        zenMode = ZenMode::ActiveGroup;
    }

    void ViewService::exitZenMode()
    {
        zenMode = ZenMode::Off;
    }

    void ViewService::update()
    {
        // Cache DeltaTime centrally only when focused; otherwise keep previous value
        if (windowFocused)
        {
            lastDeltaTime = ImGui::GetIO().DeltaTime;
        }
        for (auto const& [id, view] : views)
        {
            if (view != nullptr)
            {
                view->update();
            }
        }
    }

    void ViewService::resetDockingLayout()
    {
        if (dockSpaceID != 0)
        {
            ImGui::DockBuilderRemoveNode(dockSpaceID);
            dockingInitialized = false;
        }
    }

    CallbackHandle ViewService::onViewCreatedCallback(ViewCallbackType callback)
    {
        return viewCreatedCallbacks.add(callback);
    }

    CallbackHandle ViewService::onViewFinalizedCallback(ViewCallbackType callback)
    {
        return viewFinalizedCallbacks.add(callback);
    }

    CallbackHandle ViewService::onViewOpenedCallback(ViewCallbackType callback)
    {
        return viewOpenedCallbacks.add(callback);
    }

    CallbackHandle ViewService::onViewClosedCallback(ViewCallbackType callback)
    {
        return viewClosedCallbacks.add(callback);
    }

    CallbackHandle ViewService::onViewFocusedCallback(ViewCallbackType callback)
    {
        return viewFocusedCallbacks.add(callback);
    }

    CallbackHandle ViewService::onViewShownCallback(ViewCallbackType callback)
    {
        return viewShownCallbacks.add(callback);
    }

    CallbackHandle ViewService::onViewHiddenCallback(ViewCallbackType callback)
    {
        return viewHiddenCallbacks.add(callback);
    }

    CallbackHandle ViewService::onFileSelectionCallback(FileSelectionCallbackType callback)
    {
        return fileSelectionCallbacks.add(callback);
    }

    void ViewService::removeCallback(CallbackHandle handle)
    {
        if (handle == INVALID_CALLBACK_HANDLE)
        {
            return;
        }

        // Try to remove from each callback manager
        if (viewCreatedCallbacks.remove(handle) ||
            viewFocusedCallbacks.remove(handle) ||
            viewHiddenCallbacks.remove(handle) ||
            viewShownCallbacks.remove(handle) ||
            fileSelectionCallbacks.remove(handle))
        {
            return; // Successfully removed
        }
    }

    void ViewService::setToolViewRegisteredCallback(std::function<void(ToolViewInfo const&)> callback)
    {
        registry.onToolViewRegistered(callback);
    }

    void ViewService::setToolViewUnregisteredCallback(std::function<void(String const&)> callback)
    {
        registry.onToolViewUnregistered(callback);
    }

    String ViewService::generateViewId(String const& viewTypeId)
    {
        return viewTypeId + "-" + StringUtilities::toString(nextViewId++);
    }

    String ViewService::addExternalView(std::unique_ptr<View> view)
    {
        if (view == nullptr)
        {
            return "";
        }

        if (!view->initialize())
        {
            return "";
        }

        String const viewId = view->getId();
        views[viewId] = std::move(view);
        openViews.append(viewId);
        viewCreatedCallbacks.trigger(viewId);
        return viewId;
    }

    void ViewService::setWindowFocused(bool focused)
    {
        windowFocused = focused;

        if (focused)
        {
            lastDeltaTime = ImGui::GetIO().DeltaTime;
        }
    }

    void ViewService::initializeDockingLayout()
    {
        if (dockSpaceID == 0)
        {
            return;
        }

        deferredImGuiIniLoad = false;
        auto* settingsService = ServiceContainer::get().tryGetService<ViewSettingsService>()->getStore();
        String iniData = settingsService->get<String>("ui/docking/imgui");
        deferredImGuiIniLoad = !iniData.isEmpty();

        if (!deferredImGuiIniLoad)
        {
            ImGui::DockBuilderRemoveNode(dockSpaceID);
            ImGui::DockBuilderAddNode(dockSpaceID, ImGuiDockNodeFlags_DockSpace);
            ImGui::DockBuilderSetNodeSize(dockSpaceID, ImGui::GetMainViewport()->Size);
        }

        if (!pendingRestoreViewIds.isEmpty())
        {
            for (String const& instanceId : pendingRestoreViewIds)
            {
                auto const dashPos = instanceId.lastIndexOf('-');
                if (!dashPos.hasValue() || dashPos == 0 || dashPos == instanceId.getCount() - 1)
                {
                    continue;
                }

                String const typeId = instanceId.substring(0, dashPos.getValue());

                if (registry.canCreateToolView(typeId))
                {
                    createViewWithId(typeId, instanceId);
                }
                else if (registry.canCreateDocumentView(typeId))
                {
                    if (auto* viewSettingsService = ServiceContainer::get().tryGetService<ViewSettingsService>())
                    {
                        SettingsService* settingsService = viewSettingsService->getStore();
                        if (settingsService != nullptr)
                        {
                            ViewSettings viewSettings(settingsService, String("ui/views/") + instanceId + "/");
                            viewSettings.registerKey<String>("document/documentViewId", String());
                            viewSettings.registerKey<String>("document/decoderId", String());
                            viewSettings.registerKey<int>("document/locationKind", 0);
                            viewSettings.registerKey<String>("document/location", String());

                            String const documentViewId = viewSettings.tryGet<String>("document/documentViewId", String());
                            String const decoderId = viewSettings.tryGet<String>("document/decoderId", String());
                            int const locationKind = viewSettings.tryGet<int>("document/locationKind", 0);
                            String const location = viewSettings.tryGet<String>("document/location", String());

                            if (!documentViewId.isEmpty() && !location.isEmpty())
                            {
                                Data::ResourceLocation resourceLocation;
                                resourceLocation.kind = static_cast<Data::ResourceKind>(locationKind);

                                if (resourceLocation.kind == Data::ResourceKind::File)
                                {
                                    resourceLocation.value = Data::FileLocation{location};
                                }
                                else if (resourceLocation.kind == Data::ResourceKind::Url)
                                {
                                    resourceLocation.value = Data::UrlLocation{location};
                                }
                                else
                                {
                                    continue;
                                }

                                openResource(resourceLocation,
                                             documentViewId,
                                             decoderId,
                                             instanceId);
                            }
                        }
                    }
                }
            }

            pendingRestoreViewIds.removeAll();
        }

        if (!deferredImGuiIniLoad)
        {
            ImGui::DockBuilderFinish(dockSpaceID);
        }
        dockingInitialized = true;
    }

    void ViewService::onViewClosed(String const& viewId)
    {
        updateFocusedView();

        // Notify general close callbacks (for finalized views)
        viewClosedCallbacks.trigger(viewId);
    }

    void ViewService::updateFocusedView()
    {
        if (openViews.isEmpty())
        {
            bool hadFocus = !focusedViewId.isEmpty();
            focusedViewId.removeAll();
            syncGlobalSelectionFromView(nullptr);
            if (hadFocus)
            {
                viewFocusedCallbacks.trigger(focusedViewId);
            }

            return;
        }

        // If current focused view is still open, keep it
        if (!focusedViewId.isEmpty() &&
            std::find(openViews.begin(), openViews.end(), focusedViewId) != openViews.end())
        {
            return;
        }

        // Focus the last opened view
        focusedViewId = openViews.back();

        View* view = getView(focusedViewId);
        if (view != nullptr)
        {
            view->onActivate();

            syncGlobalSelectionFromView(view);

            viewFocusedCallbacks.trigger(focusedViewId);
        }
    }

    void ViewService::syncGlobalSelectionFromView(View* view)
    {
        auto* globalSelection = ServiceContainer::get().tryGetService<SelectionService>();
        if (globalSelection == nullptr)
        {
            return;
        }

        if (view == nullptr)
        {
            globalSelection->clearSelection();
            updateSelectionForwarding(nullptr);
            return;
        }

        Vector<SelectionItem> localItems;
        if (auto* localSel = view->getSelectionService())
        {
            localItems = localSel->getSelection();
        }

        if (dynamic_cast<DocumentView*>(view) != nullptr)
        {
            if (!view->canSelect())
            {
                auto it = documentHandles.find(view->getId());
                if (it != documentHandles.end())
                {
                    SelectionItem item;
                    item.typeId = Mosaic::getTypeId<Data::DataHandle>();
                    item.payload = static_cast<void*>(&it->second);
                    item.viewId = view->getId();
                    globalSelection->setSingleSelection(item);
                }
                else
                {
                    globalSelection->clearSelection();
                }
            }
            else
            {
                globalSelection->setSelection(localItems);
            }
        }
        else
        {
            if (view->canSelect())
            {
                globalSelection->setSelection(localItems);
            }
        }

        updateSelectionForwarding(view);
    }

    void ViewService::syncGlobalSelectionFromView(View* view, Vector<SelectionItem> const& items)
    {
        auto* globalSelection = ServiceContainer::get().tryGetService<SelectionService>();
        if (globalSelection == nullptr)
        {
            return;
        }

        if (view == nullptr)
        {
            globalSelection->clearSelection();
            updateSelectionForwarding(nullptr);
            return;
        }

        Vector<SelectionItem> const& localItems = items;

        if (dynamic_cast<DocumentView*>(view) != nullptr)
        {
            if (!view->canSelect())
            {
                auto it = documentHandles.find(view->getId());
                if (it != documentHandles.end())
                {
                    SelectionItem item;
                    item.typeId = Mosaic::getTypeId<Data::DataHandle>();
                    item.payload = static_cast<void*>(&it->second);
                    item.viewId = view->getId();
                    globalSelection->setSingleSelection(item);
                }
                else
                {
                    globalSelection->clearSelection();
                }
            }
            else
            {
                globalSelection->setSelection(localItems);
            }
        }
        else
        {
            if (view->canSelect())
            {
                globalSelection->setSelection(localItems);
            }
        }

        updateSelectionForwarding(view);
    }

    void ViewService::updateSelectionForwarding(View* view)
    {
        if (currentViewSelection != nullptr && viewSelectionChangedCallbackHandle != INVALID_CALLBACK_HANDLE)
        {
            currentViewSelection->removeCallback(viewSelectionChangedCallbackHandle);
            viewSelectionChangedCallbackHandle = INVALID_CALLBACK_HANDLE;
            currentViewSelection = nullptr;
        }

        if (view == nullptr)
        {
            return;
        }

        if (view->getCategory() == ViewCategory::Tool && !view->canSelect())
        {
            return;
        }

        auto* viewSelection = view->getSelectionService();
        auto* globalSelection = ServiceContainer::get().tryGetService<SelectionService>();
        if (viewSelection == nullptr || globalSelection == nullptr)
        {
            return;
        }

        currentViewSelection = viewSelection;
        viewSelectionChangedCallbackHandle = viewSelection->onSelectionChanged(
            [this, view](Vector<SelectionItem> const& items)
            {
                syncGlobalSelectionFromView(view, items);
            });
    }

    String ViewService::attachOpenedDocumentView(
        std::unique_ptr<View> view,
        DocumentViewInfo const& info,
        String const& target,
        String const& instanceId,
        Data::DataHandle const& handle,
        String const& providerId)
    {
        if (view == nullptr)
        {
            return "";
        }

        String const newId = instanceId.isEmpty() ? generateViewId(info.id) : instanceId;
        view->setupDocumentView(newId, info);

        if (DocumentView* docView = dynamic_cast<DocumentView*>(view.get()))
        {
            docView->setPath(target);
            String const fileName = Path(target).filename();
            if (!fileName.isEmpty())
            {
                view->setTitle(fileName);
            }
        }

        if (!view->initialize())
        {
            return "";
        }

        if (auto* viewSettingsService = ServiceContainer::get().tryGetService<ViewSettingsService>())
        {
            SettingsService* settingsService = viewSettingsService->getStore();
            if (settingsService != nullptr)
            {
                ViewSettings viewSettings(settingsService, String("ui/views/") + newId + "/");
                view->registerViewSettings(viewSettings);
                view->loadViewState(viewSettings);
                viewSettings.registerKey<String>("document/providerId", String());
                viewSettings.registerKey<String>("document/location", String());
                viewSettings.set<String>("document/providerId", providerId);
                viewSettings.set<String>("document/location", target);
                settingsService->save();
            }
        }
        else if (auto* settingsService = ServiceContainer::get().tryGetService<SettingsService>())
        {
            ViewSettings viewSettings(settingsService, String("ui/views/") + newId + "/");
            view->registerViewSettings(viewSettings);
            view->loadViewState(viewSettings);
        }

        String const vid = view->getId();
        views[vid] = std::move(view);
        openViews.append(vid);
        viewCreatedCallbacks.trigger(vid);

        documentHandles[vid] = handle;

        return vid;
    }

    void ViewService::openView(String const& viewTypeId)
    {
        ToolViewInfo const* info = registry.getToolView(viewTypeId);
        bool const allowMultiple = (info != nullptr) ? info->allowMultipleInstances : false;

        if (allowMultiple)
        {
            createView(viewTypeId);
            return;
        }

        String const existingViewId = getFirstViewOfType(viewTypeId);

        if (!existingViewId.isEmpty())
        {
            focusView(existingViewId);
            return;
        }

        String const hiddenViewId = getFirstHiddenViewOfType(viewTypeId);

        if (!hiddenViewId.isEmpty())
        {
            showView(hiddenViewId);
            return;
        }

        createView(viewTypeId);
    }

    void ViewService::openViewWith(String const& viewTypeId, String const& context)
    {
        ToolViewInfo const* info = registry.getToolView(viewTypeId);
        bool const allowMultiple = (info != nullptr) ? info->allowMultipleInstances : false;

        if (allowMultiple)
        {
            String const newViewId = createView(viewTypeId);
            if (!newViewId.isEmpty())
            {
                if (View* view = getView(newViewId))
                {
                    view->openContext(context);
                }
            }

            return;
        }

        String const existingViewId = getFirstViewOfType(viewTypeId);

        if (!existingViewId.isEmpty())
        {
            focusView(existingViewId);
            if (View* view = getView(existingViewId))
            {
                view->openContext(context);
            }

            return;
        }

        String const hiddenViewId = getFirstHiddenViewOfType(viewTypeId);

        if (!hiddenViewId.isEmpty())
        {
            showView(hiddenViewId);
            if (View* view = getView(hiddenViewId))
            {
                view->openContext(context);
            }

            return;
        }

        String const newViewId = createView(viewTypeId);
        if (!newViewId.isEmpty())
        {
            if (View* view = getView(newViewId))
            {
                view->openContext(context);
            }
        }
    }

    void ViewService::closeViewByType(String const& viewTypeId)
    {
        String const existingViewId = getFirstViewOfType(viewTypeId);

        if (!existingViewId.isEmpty())
        {
            View* view = getView(existingViewId);

            if (view != nullptr)
            {
                closeView(existingViewId);
            }
        }
    }

    void ViewService::finalizeViewsByType(String const& viewTypeId)
    {
        Vector<String> viewsToFinalize;

        for (auto const& [id, view] : views)
        {
            if (view != nullptr && view->getViewTypeId() == viewTypeId)
            {
                viewsToFinalize.append(id);
            }
        }

        for (String const& viewId : viewsToFinalize)
        {
            finalizeView(viewId);
        }
    }

    void ViewService::hideViewByType(String const& viewTypeId)
    {
        String const existingViewId = getFirstViewOfType(viewTypeId);

        if (!existingViewId.isEmpty())
        {
            View* view = getView(existingViewId);

            if (view != nullptr)
            {
                hideView(existingViewId);
            }
        }
    }

    void ViewService::toggleView(String const& viewTypeId)
    {
        String const existingViewId = getFirstViewOfType(viewTypeId);

        if (!existingViewId.isEmpty())
        {
            View* view = getView(existingViewId);
            if (view != nullptr)
            {
                hideView(existingViewId);
            }
        }
        else
        {
            String const hiddenViewId = getFirstHiddenViewOfType(viewTypeId);

            if (!hiddenViewId.isEmpty())
            {
                showView(hiddenViewId);
                return;
            }
        }
    }

    void ViewService::closeCurrentDocument()
    {
        View* focused = getFocusedView();

        if (focused != nullptr && focused->getCategory() == ViewCategory::Document)
        {
            String const focusedViewId = getFocusedViewId();
            if (!focusedViewId.isEmpty())
            {
                closeView(focusedViewId);
            }
        }
    }

    void ViewService::closeCurrentView()
    {
        String const focusedViewId = getFocusedViewId();
        if (!focusedViewId.isEmpty())
        {
            closeView(focusedViewId);
        }
    }

    void ViewService::closeAllDocuments()
    {
        Vector<String> viewsToClose;

        for (auto const& [id, view] : views)
        {
            if (view != nullptr)
            {
                viewsToClose.append(id);
            }
        }

        for (String const& viewId : viewsToClose)
        {
            closeView(viewId);
        }
    }

    void ViewService::closeAllViews()
    {
        Vector<String> viewsToClose;

        for (auto const& [id, view] : views)
        {
            if (view != nullptr)
            {
                viewsToClose.append(id);
            }
        }

        for (String const& viewId : viewsToClose)
        {
            closeView(viewId);
        }
    }

    void ViewService::finalizeAllDocuments()
    {
        Vector<String> viewsToFinalize;

        for (auto const& [id, view] : views)
        {
            if (view != nullptr && view->getCategory() == ViewCategory::Document)
            {
                viewsToFinalize.append(id);
            }
        }

        for (String const& viewId : viewsToFinalize)
        {
            finalizeView(viewId);
        }
    }

    void ViewService::finalizeAllViews()
    {
        Vector<String> viewsToFinalize;

        for (auto const& [id, view] : views)
        {
            if (view != nullptr)
            {
                viewsToFinalize.append(id);
            }
        }

        for (String const& viewId : viewsToFinalize)
        {
            finalizeView(viewId);
        }
    }

    void ViewService::closeOtherViews(String const& exceptViewId)
    {
        Vector<String> viewsToClose;

        for (String const& viewId : openViews)
        {
            if (viewId != exceptViewId)
            {
                viewsToClose.append(viewId);
            }
        }

        for (String const& viewId : viewsToClose)
        {
            closeView(viewId);
        }
    }

    void ViewService::renderTabContextMenu(String const& viewId)
    {
        // Use a unique popup ID per view, exactly like ChatView does
        String popupId = "ViewTabContext_" + viewId;

        // Check for right-click on the tab bar area - copy ChatView approach exactly
        if (ImGuiWindow* w = ImGui::GetCurrentWindow())
        {
            if (w->DockNode)
            {
                if (w->DockNode->TabBar)
                {
                    ImGuiTabBar* tabBar = w->DockNode->TabBar;

                    if (ImGui::isMouseClicked(ImGui::MouseButton::Right))
                    {
                        ImVec2 mousePos = ImGui::GetMousePos();
                        ImRect tabBarRect = tabBar->BarRect;
                        if (tabBarRect.Contains(mousePos))
                        {
                            // Don't call focusView() here - it interferes with popup state
                            ImGui::openPopup(popupId);
                        }
                    }
                }
                else
                {
                    // Fallback: when only one tab exists, the tab bar is hidden; allow right-click anywhere in the window to open menu
                    if (ImGui::isMouseClicked(ImGui::MouseButton::Right) && ImGui::isWindowHovered())
                    {
                        // Don't call focusView() here - it interferes with popup state
                        ImGui::openPopup(popupId);
                    }
                }
            }
        }

        // Render the popup menu - copy ChatView structure exactly
        if (ImGui::beginPopup(popupId))
        {
            if (ImGui::menuItem((String(Codicon::X) + " Close")))
            {
                // Defer actual close to after rendering loop, like ChatView does
                pendingCloseViewId = viewId;
            }

            if (ImGui::menuItem((String(Codicon::CloseAll) + " Close Others"), "", false, openViews.getCount() > 1))
            {
                // Defer actual close to after rendering loop
                pendingCloseOthersViewId = viewId;
            }

            if (ImGui::menuItem((String(Codicon::CloseAll) + " Close All"), "", false, !openViews.isEmpty()))
            {
                // Defer actual close to after rendering loop
                pendingCloseAllViews = true;
            }

            ImGui::endPopup();
        }
    }

    // Simple save: capture open views + ImGui docking state
    bool ViewService::saveDockingLayout()
    {
        auto settingsService = ServiceContainer::get().tryGetService<ViewSettingsService>()->getStore();
        if (settingsService == nullptr)
        {
            return false;
        }

        try
        {
            Vector<String> viewIds;
            viewIds.reserve(openViews.getCount());

            for (String const& viewId : openViews)
            {
                if (getView(viewId) != nullptr)
                {
                    viewIds.emplaceLast(viewId);
                }
            }

            settingsService->set<Vector<String>>("ui/docking/views", viewIds);

            ImGuiContext* context = ImGui::GetCurrentContext();

            if (context != nullptr)
            {
                usize iniSize = 0;
                char const* iniData = ImGui::SaveIniSettingsToMemory(&iniSize);
                if (iniData != nullptr && iniSize > 0)
                {
                    String iniString(iniData, iniSize);
                    settingsService->set<String>("ui/docking/imgui", iniString);
                }
            }

            settingsService->save();
            return true;
        }
        catch (std::exception const& e)
        {
            MOSAIC_LOG_ERROR("ViewService", "Failed to save docking layout: {}", e.what());
            return false;
        }
    }

    bool ViewService::loadDockingLayout()
    {
        auto settingsService = ServiceContainer::get().tryGetService<ViewSettingsService>()->getStore();
        if (settingsService == nullptr)
        {
            return false;
        }

        Vector<String> savedViewIds = settingsService->get<Vector<String>>("ui/docking/views");
        if (!savedViewIds.isEmpty())
        {
            pendingRestoreViewIds = savedViewIds;
            updateNextViewIdFromIds(savedViewIds);
        }

        removeOrphanedViews(settingsService, HashSet<String>(savedViewIds.begin(), savedViewIds.end()));

        // Load persisted per-view states for later application
        loadViewStates();

        return true;
    }

    void ViewService::bumpNextViewIdFromId(String const& id)
    {
        auto const dashOpt = id.lastIndexOf('-');
        if (!dashOpt.hasValue() || dashOpt.getValue() + 1 >= id.getCount())
        {
            return;
        }

        String const suffix = id.substring(dashOpt.getValue() + 1);
        int n = 0;
        for (char c : suffix)
        {
            if (c < '0' || c > '9')
            {
                return;
            }
            n = n * 10 + (c - '0');
        }

        if (n + 1 > nextViewId)
        {
            nextViewId = n + 1;
        }
    }

    void ViewService::updateNextViewIdFromIds(Vector<String> const& ids)
    {
        for (String const& id : ids)
        {
            bumpNextViewIdFromId(id);
        }
    }

    bool ViewService::saveViewStates()
    {
        auto* settingsService = ServiceContainer::get().tryGetService<ViewSettingsService>()->getStore();
        if (settingsService == nullptr)
        {
            return false;
        }

        // Remove persisted states for views that are no longer open
        {
            auto const& data = settingsService->data();
            nlohmann::json::json_pointer viewsPtr("/ui/views");
            if (data.contains(viewsPtr))
            {
                HashSet<String> openSet(openViews.begin(), openViews.end());
                nlohmann::json const& viewsObj = data.at(viewsPtr);

                if (viewsObj.is_object())
                {
                    Vector<String> keysToRemove;
                    keysToRemove.reserve(viewsObj.size());

                    for (auto const& [key, _] : viewsObj.items())
                    {
                        String id = key;

                        if (!id.isEmpty() && id.front() == '.')
                        {
                            id.removeAt(id.begin());
                        }

                        if (openSet.find(id) == openSet.end())
                        {
                            keysToRemove.emplaceLast(key);
                        }
                    }

                    for (String const& key : keysToRemove)
                    {
                        settingsService->remove("ui/views/" + key);
                    }
                }
            }
        }

        // Persist only currently open views; hidden views are treated like closed on shutdown
        for (String const& id : openViews)
        {
            auto iter = views.find(id);
            if (iter == views.end())
            {
                continue;
            }

            View* ptr = iter->second.get();
            if (ptr == nullptr)
            {
                continue;
            }

            ViewSettings viewSettings(settingsService, String("ui/views/") + id + "/");
            ptr->saveViewState(viewSettings);
        }

        settingsService->save();
        return true;
    }

    bool ViewService::loadViewStates()
    {
        auto* settingsService = ServiceContainer::get().tryGetService<SettingsService>();
        if (settingsService == nullptr)
        {
            return false;
        }

        try
        {
            return true;
        }
        catch (std::exception const& e)
        {
            MOSAIC_LOG_ERROR("ViewService", "Failed to load view states: {}", e.what());
            return false;
        }
    }

    void ViewService::registerViewState(String const& instanceId, View* view)
    {
        if (view == nullptr)
        {
            return;
        }

        auto* settingsService = ServiceContainer::get().tryGetService<ViewSettingsService>()->getStore();

        ViewSettings viewSettings(settingsService, String("ui/views/") + instanceId + "/");
        view->registerViewSettings(viewSettings);
    }

    String ViewService::createViewWithId(String const& viewTypeId, String const& instanceId)
    {
        // Check if view with this ID already exists
        if (views.find(instanceId) != views.end())
        {
            MOSAIC_LOG_WARNING("ViewService", "View with ID '{}' already exists", instanceId);
            return instanceId; // Return existing
        }

        // Create the tool view
        std::unique_ptr<View> view = registry.createToolView(viewTypeId);
        if (view == nullptr)
        {
            MOSAIC_LOG_ERROR("ViewService", "Failed to create tool view of type: {}", viewTypeId);
            return "";
        }

        // Get ToolViewInfo for setup
        ToolViewInfo const* toolInfo = registry.getToolView(viewTypeId);
        if (toolInfo == nullptr)
        {
            MOSAIC_LOG_ERROR("ViewService", "Failed to get ToolViewInfo for: {}", viewTypeId);
            return "";
        }

        // Setup the view with the specific instance ID
        view->setupToolView(instanceId, *toolInfo);

        // Prepare settings path and let the view register and load using SettingsService
        auto* viewSettingsService = ServiceContainer::get().tryGetService<ViewSettingsService>();
        if (viewSettingsService != nullptr)
        {
            auto* settingsService = viewSettingsService->getStore();
            if (settingsService != nullptr)
            {
                ViewSettings viewSettings(settingsService, String("ui/views/") + instanceId + "/");
                view->registerViewSettings(viewSettings);
                view->loadViewState(viewSettings);
            }
        }
        else
        {
            auto* settingsService = ServiceContainer::get().tryGetService<SettingsService>();
            if (settingsService != nullptr)
            {
                ViewSettings viewSettings(settingsService, String("ui/views/") + instanceId + "/");
                view->registerViewSettings(viewSettings);
                view->loadViewState(viewSettings);
            }
        }

        if (!view->initialize())
        {
            MOSAIC_LOG_ERROR("ViewService", "Failed to initialize view of type: {}", viewTypeId);
            return "";
        }

        // Add to our collections
        views[instanceId] = std::move(view);
        openViews.append(instanceId);

        // Notify callback
        viewCreatedCallbacks.trigger(instanceId);

        return instanceId;
    }

    WindowState ViewService::captureWindowState()
    {
        WindowState state;

        GLFWwindow* window = glfwGetCurrentContext();
        if (window != nullptr)
        {
            // Get current window position and size
            glfwGetWindowPos(window, &state.positionX, &state.positionY);
            glfwGetWindowSize(window, &state.width, &state.height);

            // Check if window is maximized or fullscreen
            state.isMaximized = glfwGetWindowAttrib(window, GLFW_MAXIMIZED) == GLFW_TRUE;

            auto* systemService = ServiceContainer::get().tryGetService<SystemService>();
            state.isFullScreen = systemService ? systemService->isFullScreen() : false;

            MOSAIC_LOG_DEBUG("ViewService", "Captured window state: {}x{} at {},{}, maximized={}, fullscreen={}", state.width, state.height, state.positionX, state.positionY, state.isMaximized, state.isFullScreen);
        }
        else
        {
            MOSAIC_LOG_WARNING("ViewService", "No GLFW window context available for capturing state");
        }

        return state;
    }

    void ViewService::applyWindowState(WindowState const& state)
    {
        GLFWwindow* window = glfwGetCurrentContext();
        if (window == nullptr)
        {
            MOSAIC_LOG_WARNING("ViewService", "No GLFW window context available for applying state");
            return;
        }

        MOSAIC_LOG_DEBUG("ViewService", "Applying window state: {}x{} at {},{}, maximized={}, fullscreen={}", state.width, state.height, state.positionX, state.positionY, state.isMaximized, state.isFullScreen);

        // Don't restore if currently fullscreen - let user exit fullscreen first
        auto* systemService = ServiceContainer::get().tryGetService<SystemService>();
        if (systemService && systemService->isFullScreen())
        {
            MOSAIC_LOG_DEBUG("ViewService", "Skipping window state restore - currently in fullscreen");
            return;
        }

        // Handle exiting fullscreen if needed
        if (!state.isFullScreen && systemService && systemService->isFullScreen())
        {
            // Currently fullscreen but shouldn't be - exit fullscreen first
            systemService->toggleFullScreen();
            MOSAIC_LOG_DEBUG("ViewService", "Exited fullscreen to restore window state");
        }

        // Apply size and position first (even if we plan to maximize or go fullscreen)
        // This ensures the window has proper dimensions before state changes
        glfwSetWindowSize(window, state.width, state.height);
        glfwSetWindowPos(window, state.positionX, state.positionY);

        // Apply maximized state next (even if going fullscreen - better transition)
        if (state.isMaximized && glfwGetWindowAttrib(window, GLFW_MAXIMIZED) != GLFW_TRUE)
        {
            glfwMaximizeWindow(window);
            MOSAIC_LOG_DEBUG("ViewService", "Applied maximized state");
        }
        else if (!state.isMaximized && glfwGetWindowAttrib(window, GLFW_MAXIMIZED) == GLFW_TRUE)
        {
            glfwRestoreWindow(window);
            // Apply size/position after restoring
            glfwSetWindowSize(window, state.width, state.height);
            glfwSetWindowPos(window, state.positionX, state.positionY);
        }

        // Schedule fullscreen for later with a delay to let window settle
        if (state.isFullScreen && systemService && !systemService->isFullScreen())
        {
            pendingFullScreen = true;
            fullscreenDelayFrames = 30; // ~0.5 seconds at 60fps
            MOSAIC_LOG_DEBUG("ViewService", "Scheduled fullscreen mode for {} frames from now", fullscreenDelayFrames);
        }
    }

    bool ViewService::saveWindowState()
    {
        auto settingsService = ServiceContainer::get().tryGetService<ViewSettingsService>()->getStore();
        if (settingsService == nullptr)
        {
            MOSAIC_LOG_WARNING("ViewService", "Cannot save window state: SettingsService unavailable");
            return false;
        }

        try
        {
            WindowState state = captureWindowState();

            // Save individual settings (no embedded JSON!)
            settingsService->set<int>("ui/window/positionX", state.positionX);
            settingsService->set<int>("ui/window/positionY", state.positionY);
            settingsService->set<int>("ui/window/width", state.width);
            settingsService->set<int>("ui/window/height", state.height);
            settingsService->set<bool>("ui/window/isMaximized", state.isMaximized);
            settingsService->set<bool>("ui/window/isFullScreen", state.isFullScreen);
            settingsService->save();

            MOSAIC_LOG_DEBUG("ViewService", "Saved window state: {}x{} at {},{}, maximized={} to individual settings", state.width, state.height, state.positionX, state.positionY, state.isMaximized);
            return true;
        }
        catch (std::exception const& e)
        {
            MOSAIC_LOG_ERROR("ViewService", "Failed to save window state: {}", e.what());
            return false;
        }
    }

    bool ViewService::loadWindowState()
    {
        auto settingsService = ServiceContainer::get().tryGetService<ViewSettingsService>()->getStore();
        if (settingsService == nullptr)
        {
            MOSAIC_LOG_WARNING("ViewService", "Cannot load window state: SettingsService unavailable");
            return false;
        }

        try
        {
            // Check if any window state settings actually exist (not just defaults)
            bool hasAnyWindowSettings = settingsService->contains("ui/window/positionX") ||
                                        settingsService->contains("ui/window/positionY") ||
                                        settingsService->contains("ui/window/width") ||
                                        settingsService->contains("ui/window/height") ||
                                        settingsService->contains("ui/window/isMaximized") ||
                                        settingsService->contains("ui/window/isFullScreen");

            if (!hasAnyWindowSettings)
            {
                MOSAIC_LOG_DEBUG("ViewService", "No saved window state found");
                return false;
            }

            // Load individual settings (no JSON parsing!)
            WindowState state;
            state.positionX = settingsService->get<int>("ui/window/positionX");
            state.positionY = settingsService->get<int>("ui/window/positionY");
            state.width = settingsService->get<int>("ui/window/width");
            state.height = settingsService->get<int>("ui/window/height");
            state.isMaximized = settingsService->get<bool>("ui/window/isMaximized");
            state.isFullScreen = settingsService->get<bool>("ui/window/isFullScreen");

            // Apply the loaded state
            applyWindowState(state);
            MOSAIC_LOG_DEBUG("ViewService", "Loaded and applied window state: {}x{} at {},{}, maximized={}, fullscreen={} from individual settings", state.width, state.height, state.positionX, state.positionY, state.isMaximized, state.isFullScreen);
            return true;
        }
        catch (std::exception const& e)
        {
            MOSAIC_LOG_ERROR("ViewService", "Failed to load window state: {}", e.what());
            return false;
        }
    }

}
