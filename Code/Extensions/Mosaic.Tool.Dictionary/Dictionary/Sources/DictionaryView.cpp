#include "DictionaryView.hpp"
#include "Mosaic/Network/Url.hpp"

#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/UI/ImGui.hpp"

#include <nlohmann/json.hpp>

namespace Mosaic
{
    DictionaryView::DictionaryView()
        : ToolView(UI::ViewLayoutFlags::None)
    {
        loadSettings();
    }

    bool DictionaryView::initialize()
    {
        loadSettings();
        return true;
    }

    void DictionaryView::renderContent()
    {
        loadSettings();

        ImGui::setWindowSize(ImVec2(460, 360), ImGui::Cond::FirstUseEver);

        float const toolbarHeight = 36.0f;

        if (ImGui::beginChild("DictionaryToolbar", ImVec2(0, toolbarHeight), ImGui::ChildFlags::FrameStyle, ImGui::WindowFlags::NoScrollbar | ImGui::WindowFlags::NoScrollWithMouse))
        {
            if (ImGui::beginTable("DictionaryToolbarTable", 2, ImGui::TableFlags::SizingFixedFit | ImGui::TableFlags::NoHostExtendX, ImVec2(0, toolbarHeight)))
            {
                ImGui::tableSetupColumn("Query", ImGui::TableColumnFlags::WidthStretch, 1.0f);
                ImGui::tableSetupColumn("Lookup", ImGui::TableColumnFlags::WidthFixed, 100.0f);

                ImGui::tableNextRow();

                // Column 0: label + search box (stretches)
                ImGui::tableSetColumnIndex(0);
                ImGui::alignTextToFramePadding();
                ImGui::text("Enter a word:");
                ImGui::sameLine();
                {
                    float const avail = ImGui::getContentSize().x;
                    bool changed = dropdownSearchBox.render(
                        "##DictionaryQuery", query, [this](String const& text)
                        {
                            return getSuggestions(text);
                        },
                        "Search word...",
                        avail,
                        [this](String const& value)
                        {
                            performLookup();
                        });
                }

                // Column 1: lookup button
                ImGui::tableSetColumnIndex(1);
                if (ImGui::button("Lookup"))
                {
                    performLookup();
                }

                ImGui::endTable();
            }
        }
        ImGui::endChild();

        if (ImGui::beginChild("DictionaryScroll", ImVec2(0, 0), ImGui::ChildFlags::None, ImGui::WindowFlags::AlwaysVerticalScrollbar))
        {
            ImGui::spacing();
            if (isLoading)
            {
                ImGui::text(String("Looking up '") + query + "'...");
            }
            else
            {
                if (hasResult)
                {
                    renderStyledResult(lastResult);
                }
                else
                {
                    ImGui::textWrapped(resultText);
                }
            }
        }
        ImGui::endChild();
    }

    void DictionaryView::loadSettings()
    {
    }

    void DictionaryView::performLookup()
    {
        if (query.isEmpty())
        {
            resultText = "";
            return;
        }

        startRequest(query);
    }

    void DictionaryView::update()
    {
        if (pendingRequest.valid())
        {
            auto status = pendingRequest.wait_for(std::chrono::milliseconds(0));
            if (status == std::future_status::ready)
            {
                auto response = pendingRequest.get();
                handleResponse(response);
                isLoading = false;
            }
        }

        // Handle async suggestions
        if (pendingSuggestion.valid())
        {
            auto s = pendingSuggestion.wait_for(std::chrono::milliseconds(0));
            if (s == std::future_status::ready)
            {
                auto response = pendingSuggestion.get();
                if (response.isSuccess())
                {
                    try
                    {
                        auto arr = nlohmann::json::parse(response.body);
                        Vector<String> items;
                        if (arr.is_array())
                        {
                            for (auto const& item : arr)
                            {
                                String w = item.value("word", "");
                                if (!w.isEmpty())
                                {
                                    items.append(w);
                                }
                                if (items.getCount() >= 20)
                                {
                                    break;
                                }
                            }
                        }
                        suggestionItems = std::move(items);
                        lastSuggestionQuery = pendingSuggestionQuery;
                    }
                    catch (...)
                    {
                    }
                }
                pendingSuggestion = std::future<Network::HttpResponse>();
            }
        }
    }

    void DictionaryView::startRequest(String const& word)
    {
        String const base = ExtensionSettings::get<String>("apiBaseUrl");
        String const path = base + "/en/" + Network::UrlUtilities::urlEncode(word);

        httpClient.setBaseUrl("");
        httpClient.setDefaultHeader("User-Agent", "Mosaic Dictionary Extension/1.0");
        httpClient.setDefaultHeader("Accept", "application/json, */*");
        isLoading = true;
        resultText.removeAll();
        hasResult = false;
        MOSAIC_LOG_INFO("Dictionary", "Requesting: {}", path);
        lastRequested = word;
        pendingRequest = httpClient.getAsyncRequest(path);
    }

    void DictionaryView::handleResponse(Network::HttpResponse const& response)
    {
        if (!response.isSuccess())
        {
            if (response.statusCode == 404)
            {
                resultText = lastRequested.isEmpty() ? String("No results.") : ("No results for '" + lastRequested + "'.");
            }
            else
            {
                resultText = String("Error ") + StringUtilities::toString(response.statusCode) + ": " + response.error;
            }

            return;
        }

        try
        {
            auto json = nlohmann::json::parse(response.body);

            if (!json.is_array() || json.empty())
            {
                resultText = "No results.";
                return;
            }

            lastResult = json[0];
            hasResult = true;
            resultText.removeAll();
        }
        catch (std::exception const& e)
        {
            resultText = String("Failed to parse response: ") + e.what();
            hasResult = false;
        }
    }

    void DictionaryView::renderStyledResult(nlohmann::json const& entry)
    {
        String const word = entry.value("word", "");
        if (!word.isEmpty())
        {
            ImGui::PushFont(nullptr);
            ImGui::text(word);
            ImGui::PopFont();
        }

        if (entry.contains("phonetics") && entry["phonetics"].is_array())
        {
            String phonetics;

            for (auto const& ph : entry["phonetics"])
            {
                auto txt = ph.value("text", "");
                if (!txt.empty())
                {
                    if (!phonetics.isEmpty())
                        phonetics += "  ";
                    phonetics += txt;
                }
            }

            if (!phonetics.isEmpty())
            {
                ImGui::textDisabled(phonetics);
            }
        }

        ImGui::spacing();

        if (entry.contains("meanings") && entry["meanings"].is_array())
        {
            for (auto const& meaning : entry["meanings"])
            {
                String const pos = meaning.value("partOfSpeech", "");
                if (!pos.isEmpty())
                {
                    ImGui::separator();
                    ImGui::text(pos);
                }

                if (meaning.contains("definitions") && meaning["definitions"].is_array())
                {
                    int index = 1;

                    for (auto const& def : meaning["definitions"])
                    {
                        String const defText = def.value("definition", "");
                        if (!defText.isEmpty())
                        {
                            ImGui::bulletTextFormat("{}. {}", index++, defText);
                        }
                        String const example = def.value("example", "");
                        if (!example.isEmpty())
                        {
                            ImGui::textDisabled(example);
                        }
                    }
                    ImGui::spacing();
                }
            }
        }
    }

    Vector<String> DictionaryView::getSuggestions(String const& text)
    {
        // Serve from cache immediately
        if (text.getCount() >= static_cast<size_t>(suggestionMinChars))
        {
            // Kick off background fetch if needed
            maybeStartSuggestionRequest(text);
        }
        else
        {
            suggestionItems.removeAll();
        }

        return suggestionItems;
    }

    void DictionaryView::maybeStartSuggestionRequest(String const& text)
    {
        auto now = std::chrono::steady_clock::now();
        if (text == lastSuggestionQuery && suggestionItems.getCount() > 0)
        {
            return;
        }

        if (pendingSuggestion.valid())
        {
            return; // in-flight
        }

        if (lastSuggestionDispatch.time_since_epoch().count() != 0)
        {
            auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now - lastSuggestionDispatch).count();
            if (ms < suggestionThrottleMs)
            {
                return;
            }
        }

        String const sugBase = ExtensionSettings::get<String>("suggestionApiBaseUrl");
        String const url = sugBase + "?s=" + Network::UrlUtilities::urlEncode(text);
        suggestionClient.setBaseUrl("");
        suggestionClient.setDefaultHeader("User-Agent", "Mosaic Dictionary Extension/1.0");
        suggestionClient.setDefaultHeader("Accept", "application/json, */*");
        pendingSuggestionQuery = text;
        lastSuggestionDispatch = now;
        pendingSuggestion = suggestionClient.getAsyncRequest(url);
    }
}
