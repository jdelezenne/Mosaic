#pragma once

#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Network/HttpClient.hpp"
#include "Mosaic/UI/DropdownSearchBox.hpp"
#include "Mosaic/UI/ToolView.hpp"

#include <future>
#include <nlohmann/json.hpp>

namespace Mosaic
{
    class DictionaryView final : public UI::ToolView
    {
    private:
        String query;
        String resultText;
        bool isLoading = false;
        std::future<Network::HttpResponse> pendingRequest;
        Network::HttpClient httpClient;
        UI::DropdownSearchBox dropdownSearchBox;
        String lastRequested;
        bool hasResult = false;
        nlohmann::json lastResult;

        // Suggestions state (async + throttled)
        Vector<String> suggestionItems;
        String pendingSuggestionQuery;
        String lastSuggestionQuery;
        std::future<Network::HttpResponse> pendingSuggestion;
        std::chrono::steady_clock::time_point lastSuggestionDispatch{};
        int suggestionThrottleMs = 250;
        int suggestionMinChars = 2;
        Network::HttpClient suggestionClient;

    public:
        DictionaryView();
        ~DictionaryView() override = default;

        bool initialize() override;
        void update() override;

    protected:
        void renderContent() override;

    private:
        void loadSettings();
        void performLookup();
        void startRequest(String const& word);
        void handleResponse(Network::HttpResponse const& response);
        void renderStyledResult(nlohmann::json const& resultJson);
        Vector<String> getSuggestions(String const& text);
        void maybeStartSuggestionRequest(String const& text);
    };
}
