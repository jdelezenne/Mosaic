#include "NewsView.hpp"

#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/UI/ImageCache.hpp"
#include "Mosaic/UI/Utilities.hpp"
#include "Mosaic/UI/ViewService.hpp"

#include <algorithm>

namespace Mosaic
{
    NewsView::NewsView()
        : ToolView(UI::ViewLayoutFlags::None)
        , newsService(std::make_unique<NewsService>())
    {
    }

    NewsView::~NewsView()
    {
        if (newsService)
        {
            newsService->finalize();
        }
    }

    bool NewsView::initialize()
    {
        if (!newsService->initialize())
        {
            return false;
        }

        loadSettings();

        newsService->setDataCallback([this](NewsData const& data)
                                     {
                                         currentData = data;
                                     });

        newsService->setLoadingCallback([this](bool loading)
                                        {
                                            isLoading = loading;
                                        });

        newsService->setErrorCallback([this](String const& message)
                                      {
                                          errorText = message;
                                      });

        newsService->setFilters(language, country, category, maxAgeHours);
        newsService->refresh();
        return true;
    }

    void NewsView::renderContent()
    {
        // Detect API key changes made in Settings
        String const currentKey = ExtensionSettings::get<String>("api/key");
        if (currentKey != apiKey)
        {
            apiKey = currentKey;
            String const currentBase = ExtensionSettings::get<String>("api/baseUrl");
            newsService->setApi(currentBase, apiKey);
            errorText.removeAll();
            if (!apiKey.isEmpty())
            {
                newsService->refresh();
            }
        }

        renderHeader();

        ImVec2 const avail = ImGui::getContentSize();
        if (ImGui::beginChild("NewsContent", ImVec2(0, avail.y), ImGui::ChildFlags::None, ImGui::WindowFlags::AlwaysVerticalScrollbar))
        {
            if (apiKey.isEmpty())
            {
                ImGui::textDisabled("API key not set.");
                ImGui::sameLine();
                if (ImGui::SmallButton("⚙ Settings"))
                {
                    openSettings();
                }
                ImGui::endChild();
                return;
            }

            if (!errorText.isEmpty())
            {
                ImGui::textColored(ImVec4(1, 0.3f, 0.3f, 1), errorText);
            }

            if (isLoading && currentData.articles.isEmpty())
            {
                ImGui::text("Loading news...");
            }
            else
            {
                renderArticles();
            }
        }
        ImGui::endChild();
    }

    void NewsView::renderHeader()
    {
        ImGui::pushStyleVar(ImGui::StyleVar::WindowPadding, ImVec2(8, 8));
        ImGui::pushStyleVar(ImGui::StyleVar::ItemSpacing, ImVec2(4, 4));

        float const buttonWidth = 28.0f;
        float const spacing = ImGui::getStyle().ItemSpacing.x;
        float const controlsWidth = (buttonWidth * 2.0f) + spacing; // refresh + gear
        float const avail = ImGui::getContentSize().x;
        float const searchWidth = avail > (controlsWidth + 60.0f) ? (avail - controlsWidth - spacing) : 200.0f;

        searchBox.render("##newsSearch", searchQuery, "Search headlines…", searchWidth, [this]()
                         {
                             // Enter triggers refresh with current filters
                             newsService->setFilters(language, country, category, maxAgeHours);
                             newsService->refresh();
                         });
        ImGui::sameLine();

        if (ImGui::button("$(sync)", ImVec2(buttonWidth, 0)) && !isLoading)
        {
            newsService->setFilters(language, country, category, maxAgeHours);
            newsService->refresh();
        }
        ImGui::sameLine();
        if (ImGui::button("$(gear)", ImVec2(buttonWidth, 0)))
        {
            ImGui::openPopup("NewsOptions");
        }

        if (ImGui::beginPopup("NewsOptions"))
        {
            ImGui::text("Filters");
            ImGui::separator();

            ImGui::inputTextWithHint("Language", "en, fr, es…", language);
            ImGui::inputTextWithHint("Country", "US, FR…", country);
            ImGui::inputTextWithHint("Category", "general, world, tech…", category);
            ImGui::InputInt("Max age (hours)", &maxAgeHours);

            ImGui::separator();
            ImGui::text("API");
            if (ImGui::SmallButton("Open Settings"))
            {
                ImGui::CloseCurrentPopup();
                openSettings();
            }

            ImGui::separator();
            ImGui::text("Display");
            ImGui::checkbox("Compact cards", &compactCards);
            ImGui::checkbox("Show images", &showImages);

            if (ImGui::button("Apply"))
            {
                saveSettings();
                newsService->setFilters(language, country, category, maxAgeHours);
                newsService->refresh();
                ImGui::CloseCurrentPopup();
            }

            ImGui::endPopup();
        }

        ImGui::popStyleVar(2);
    }

    void NewsView::renderArticles()
    {
        ImGui::pushStyleVar(ImGui::StyleVar::ItemSpacing, ImVec2(8, 8));

        int shown = 0;
        for (auto const& a : currentData.articles)
        {
            if (!searchQuery.isEmpty())
            {
                String titleLower = StringUtilities::toLower(a.title);
                String queryLower = StringUtilities::toLower(searchQuery);

                if (titleLower.findFirst(queryLower) == String::InvalidIndex)
                {
                    continue;
                }
            }

            renderArticleCard(a);
            ++shown;
            ImGui::separator();
        }

        // Infinite scroll: when scrolled to bottom, request more
        if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 2.0f && !isLoading && shown > 0)
        {
            newsService->loadMore();
        }

        ImGui::popStyleVar();
    }

    void NewsView::renderArticleCard(NewsArticle const& article)
    {
        ImGui::beginGroup();

        // Optional image on the left
        renderArticleImage(article);
        ImGui::sameLine();

        // Bold title
        {
            UI::ScopedFont scopedFont(UI::getBoldFont());
            ImGui::textWrapped(article.title);
        }

        // Summary (lighter color), clamp to N lines with tooltip
        if (!article.description.isEmpty())
        {
            int const maxLines = ExtensionSettings::get<int>("ui/summaryMaxLines");
            String clipped = article.description;
            if (maxLines > 0)
            {
                int count = 0;
                size_t pos = 0;
                while (count < maxLines && (pos = clipped.findFirstOf('\n', pos)) != String::InvalidIndex)
                {
                    ++count;
                    ++pos;
                }
                if (count >= maxLines && pos < clipped.getCount())
                {
                    clipped = clipped.substring(0, pos) + "...";
                }
            }

            ImGui::textDisabled(clipped);

            if (ImGui::isItemHovered())
            {
                float const maxTooltipWidthPx = 420.0f;
                if (ImGui::beginTooltip())
                {
                    ImGui::PushTextWrapPos(maxTooltipWidthPx);
                    ImGui::text(article.description);
                    ImGui::PopTextWrapPos();
                    ImGui::endTooltip();
                }
            }
        }

        // Source and date (different subtle tint)
        {
            ImGui::textColoredFormat(ImVec4(0.6f, 0.65f, 0.7f, 1.0f), "{} {}", article.sourceName, article.publishedAt);
        }

        // Read button, with codicon and unique ID scope per article
        if (!article.url.isEmpty())
        {
            ImGui::pushID(article.id);

            if (ImGui::smallButton("$(book) Read"))
            {
                if (auto* systemService = MOSAIC_SERVICE(SystemService))
                {
                    systemService->openUrl(article.url);
                }
            }

            ImGui::popID();
        }

        ImGui::endGroup();
    }

    void NewsView::renderArticleImage(NewsArticle const& article)
    {
        if (!showImages || article.imageUrl.isEmpty())
        {
            return;
        }

        String const cachedPath = newsService->getCachedImagePath(article.imageUrl);
        if (cachedPath.isEmpty())
        {
            return;
        }

        if (auto* systemService = MOSAIC_SERVICE(SystemService))
        {
            static std::unique_ptr<ImageCache> imageCache;
            if (imageCache == nullptr)
            {
                imageCache = std::make_unique<ImageCache>(systemService);
            }

            CachedImage const* image = imageCache->getImage(cachedPath);

            if (image != nullptr && image->isLoaded && image->textureId != 0)
            {
                float const maxH = compactCards ? 48.0f : 72.0f;
                float const ratio = static_cast<float>(image->width) / static_cast<float>(image->height);
                ImVec2 size(maxH * ratio, maxH);

                ImGui::Image(static_cast<ImTextureID>(image->textureId), size);
            }
        }
    }

    void NewsView::loadSettings()
    {
        language = ExtensionSettings::get<String>("filters/language");
        country = ExtensionSettings::get<String>("filters/country");
        category = ExtensionSettings::get<String>("filters/category");
        maxAgeHours = ExtensionSettings::get<int>("filters/maxAgeHours");
        compactCards = ExtensionSettings::get<bool>("ui/compactCards");
        showImages = ExtensionSettings::get<bool>("ui/showImages");
        apiKey = ExtensionSettings::get<String>("api/key");
    }

    void NewsView::saveSettings()
    {
        ExtensionSettings::set("filters/language", language);
        ExtensionSettings::set("filters/country", country);
        ExtensionSettings::set("filters/category", category);
        ExtensionSettings::set("filters/maxAgeHours", maxAgeHours);
        ExtensionSettings::set("ui/compactCards", compactCards);
        ExtensionSettings::set("ui/showImages", showImages);
    }

    void NewsView::openSettings()
    {
        MOSAIC_WITH_SERVICE(UI::ViewService, {
            service->openViewWith("tool.settings", "Mosaic.Tool.News");
        });
    }
}
