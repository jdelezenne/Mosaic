#pragma once

#include "Mosaic/Core/Common.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Data/DataHandle.hpp"
#include "Mosaic/Services/SelectionService.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/UI/SearchBox.hpp"
#include "Mosaic/UI/ViewProvider.hpp"
#include "Mosaic/UI/ViewType.hpp"

#include <nlohmann/json.hpp>

namespace Mosaic::UI
{
    enum class DockPosition
    {
        Center,
        Left,
        Right,
        Top,
        Bottom,
    };

    enum class ViewLayoutFlags : uint8_t
    {
        None = 0,
        ToolBar = 1 << 0,
        StatusBar = 1 << 1,
        ContentScroll = 1 << 2,
    };

    MOSAIC_ENUM_CLASS_OPERATORS(ViewLayoutFlags)

    class ViewSettings final
    {
    private:
        SettingsService* settingsService = nullptr;

        String basePath;

    public:
        ViewSettings(SettingsService* settingsService, String path)
            : settingsService(settingsService)
            , basePath(std::move(path))
        {
        }

        SettingsService* getService() const
        {
            return settingsService;
        }

        String const& getBasePath() const
        {
            return basePath;
        }

        template <typename T>
        void registerKey(String const& key, T const& defaultValue = T{}) const
        {
            settingsService->registerSetting(SettingsPath(basePath + key), defaultValue);
        }

        template <typename T>
        void set(String const& key, T const& value) const
        {
            settingsService->set<T>(SettingsPath(basePath + key), value);
        }

        template <typename T>
        T get(String const& key) const
        {
            return settingsService->get<T>(SettingsPath(basePath + key));
        }

        template <typename T>
        T tryGet(String const& key, T const& fallback) const
        {
            return settingsService->tryGet<T>(SettingsPath(basePath + key), fallback);
        }
    };

    class View
    {
    private:
        ViewCategory category;
        DockPosition dockPosition = DockPosition::Center;
        CloseAction closeAction = CloseAction::Hide;
        ViewLayoutFlags layoutFlags = ViewLayoutFlags::None;
        String viewId;
        String viewTypeId;
        String title;
        String icon;
        bool visible = true;
        bool dirty = false;
        std::unique_ptr<Mosaic::SelectionService> selectionService;
        Mosaic::UI::SearchBox* registeredSearchBox = nullptr;

    public:
        View(ViewCategory category, ViewLayoutFlags flags = ViewLayoutFlags::None);
        virtual ~View() = default;

        ViewCategory getCategory() const
        {
            return category;
        }

        DockPosition getDockPosition() const
        {
            return dockPosition;
        }

        CloseAction getCloseAction() const
        {
            return closeAction;
        }

        // View identification
        String const& getId() const
        {
            return viewId;
        }

        String const& getViewTypeId() const
        {
            return viewTypeId;
        }

        // Visuals
        String const& getTitle() const
        {
            return title;
        }

        void setTitle(String const& value)
        {
            title = value;
        }

        void resetTitle();

        String const& getIcon() const
        {
            return icon;
        }

        void setIcon(String const& value)
        {
            icon = value;
        }

        bool isVisible() const
        {
            return visible;
        }

        void setVisible(bool value)
        {
            visible = value;
        }

        bool isDirty() const
        {
            return dirty;
        }

        void setDirty(bool value)
        {
            dirty = value;
        }

        String getImGuiText() const
        {
            return icon + " " + title + "###" + viewId;
        }

        virtual bool initialize()
        {
            return true;
        }

        virtual void finalize()
        {
        }

        virtual void render();

        virtual void update()
        {
        }

        virtual bool refresh()
        {
            return false;
        }

        virtual bool canSelect() const
        {
            return false;
        }

        virtual bool canClose() const
        {
            return true;
        }

        virtual void onActivate()
        {
        }

        virtual void onDeactivate()
        {
        }

        virtual void onKeyPressed([[maybe_unused]] int key, [[maybe_unused]] int mods)
        {
        }

        virtual bool openContext([[maybe_unused]] String const& context)
        {
            return false;
        }

        // Settings-based persistence API (hidden settings under ui/views/{viewId})
        virtual void registerViewSettings([[maybe_unused]] ViewSettings& settings)
        {
        }

        virtual void saveViewState([[maybe_unused]] ViewSettings const& settings) const
        {
        }

        virtual void loadViewState([[maybe_unused]] ViewSettings const& settings)
        {
        }

        void setupToolView(String const& id, ToolViewInfo const& info);
        void setupDocumentView(String const& id, DocumentViewInfo const& info);

        Mosaic::SelectionService* getSelectionService()
        {
            if (selectionService == nullptr)
            {
                selectionService = std::make_unique<Mosaic::SelectionService>();
                selectionService->initialize();
            }

            return selectionService.get();
        }

        Mosaic::SelectionService const* getSelectionService() const
        {
            return selectionService.get();
        }

        bool focusSearchBox()
        {
            if (registeredSearchBox == nullptr)
            {
                return false;
            }

            registeredSearchBox->setFocusRequested(true);
            return true;
        }

        bool hasSearchBox() const
        {
            return registeredSearchBox != nullptr;
        }

        bool canContentScroll() const
        {
            return Mosaic::hasFlag(layoutFlags, ViewLayoutFlags::ContentScroll);
        }

        bool hasToolBar() const
        {
            return Mosaic::hasFlag(layoutFlags, ViewLayoutFlags::ToolBar);
        }

        bool hasStatusBar() const
        {
            return Mosaic::hasFlag(layoutFlags, ViewLayoutFlags::StatusBar);
        }

    protected:
        void registerSearchBox(Mosaic::UI::SearchBox* searchBox)
        {
            registeredSearchBox = searchBox;
        }

        virtual void renderToolBar()
        {
        }

        virtual void renderStatusBar()
        {
        }

        virtual void renderContent()
        {
        }
    };
}
