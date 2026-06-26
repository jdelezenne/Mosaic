#pragma once

#include "SearchCriteriaUI.hpp"
#include "SearchTypes.hpp"

#include "Mosaic/UI/Dialog.hpp"
#include "Mosaic/UI/ToolView.hpp"

namespace Mosaic
{
    class CollectionsService;
}

namespace Mosaic
{
    class CollectionsView final : public UI::ToolView
    {
    private:
        CollectionsService* collectionsService = nullptr;

        int selectedIndex = -1;
        bool editingSmart = false;
        String editingSmartId;
        String smartName;
        UI::Dialog createSmartDialog;
        Files::SearchRequest smartRequest;

    public:
        CollectionsView();
        ~CollectionsView() override;

        bool initialize() override;
        void finalize() override;
        void update() override;

    protected:
        void registerViewSettings(UI::ViewSettings& settings) override;
        void saveViewState(UI::ViewSettings const& settings) const override;
        void loadViewState(UI::ViewSettings const& settings) override;

        bool refresh() override
        {
            return false;
        }

        void renderToolBar() override;
        void renderContent() override;
    };
}
