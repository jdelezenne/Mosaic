#pragma once

#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/UI/ToolView.hpp"
#include "NewsService.hpp"

#include "Mosaic/UI/SearchBox.hpp"

namespace Mosaic
{
    class NewsView final : public UI::ToolView
    {
    private:
        std::unique_ptr<NewsService> newsService;
        bool isLoading = false;
        String errorText;

        // Filters/UI state
        String language;
        String country;
        String category;
        int maxAgeHours = 24;
        bool compactCards = true;
        bool showImages = true;
        String searchQuery;
        String apiKey;

        NewsData currentData;

        UI::SearchBox searchBox;

    public:
        NewsView();
        ~NewsView() override;

        bool initialize() override;
        void finalize() override
        {
        }

    protected:
        void renderContent() override;

    private:
        void loadSettings();
        void saveSettings();
        void openSettings();

        void renderHeader();
        void renderArticles();
        void renderArticleCard(NewsArticle const& article);
        void renderArticleImage(NewsArticle const& article);
    };
}
