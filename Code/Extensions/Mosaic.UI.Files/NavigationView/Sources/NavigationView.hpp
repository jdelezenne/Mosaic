#pragma once

#include "Mosaic/UI/ToolView.hpp"

namespace Mosaic
{
    class SystemService;
    class SettingsService;

    namespace UI
    {
        class ViewService;
    }
}

namespace Mosaic
{
    using NavigationCallback = std::function<void(String const&)>;

    class NavigationView final : public UI::ToolView
    {
    private:
        SystemService* systemService = nullptr;
        SettingsService* settingsService = nullptr;
        UI::ViewService* viewService = nullptr;

        NavigationCallback navigationCallback;

    public:
        enum class NavSection
        {
            Volumes,
            Locations,
            Recent,
            Favorites,
        };

    private:
        NavSection selectedSection = NavSection::Volumes;
        String selectedPath;
        String activeContextPath;

        bool volumesOpen = true;
        bool locationsOpen = true;
        bool recentsOpen = true;
        bool favoritesOpen = true;

    public:
        NavigationView();

        bool initialize() override;
        void registerViewSettings(UI::ViewSettings& settings) override;
        void saveViewState(UI::ViewSettings const& settings) const override;
        void loadViewState(UI::ViewSettings const& settings) override;

    protected:
        void renderContent() override;

        void setNavigationCallback(NavigationCallback callback);
        void addFavorite(String const& path);
        void removeFavorite(String const& path);

    private:
        void navigateTo(String const& path);
    };
}
