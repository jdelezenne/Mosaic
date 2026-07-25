#include "CollectionsView.hpp"
#include "CollectionsService.hpp"
#include "SearchCriteriaUI.hpp"

#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Storage/TextUtilities.hpp"
#include "Mosaic/UI/IWindowService.hpp"
#include "Mosaic/UI/ImGuiScoped.hpp"

namespace Mosaic
{
    static String encodeUtf8FromCodepoint(uint32_t codepoint)
    {
        String out;
        if (codepoint <= 0x7F)
        {
            out.append(static_cast<char>(codepoint));
        }
        else if (codepoint <= 0x7FF)
        {
            out.append(static_cast<char>(0xC0 | ((codepoint >> 6) & 0x1F)));
            out.append(static_cast<char>(0x80 | (codepoint & 0x3F)));
        }
        else if (codepoint <= 0xFFFF)
        {
            out.append(static_cast<char>(0xE0 | ((codepoint >> 12) & 0x0F)));
            out.append(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F)));
            out.append(static_cast<char>(0x80 | (codepoint & 0x3F)));
        }
        else
        {
            out.append(static_cast<char>(0xF0 | ((codepoint >> 18) & 0x07)));
            out.append(static_cast<char>(0x80 | ((codepoint >> 12) & 0x3F)));
            out.append(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F)));
            out.append(static_cast<char>(0x80 | (codepoint & 0x3F)));
        }
        return out;
    }

    static Vector<String>& getEmojiCatalog()
    {
        static bool initialized = false;
        static Vector<String> emojis;
        if (!initialized)
        {
            auto addRange = [&](uint32_t first, uint32_t last)
            {
                for (uint32_t cp = first; cp <= last; ++cp)
                {
                    String e = encodeUtf8FromCodepoint(cp);

                    if (TextUtilities::isEmojiString(e))
                    {
                        emojis.append(std::move(e));
                    }
                }
            };
            addRange(0x1F600, 0x1F64F);
            addRange(0x1F300, 0x1F5FF);
            addRange(0x1F680, 0x1F6FF);
            addRange(0x1F900, 0x1F9FF);
            addRange(0x2600, 0x26FF);
            addRange(0x2700, 0x27BF);
            addRange(0x25A0, 0x25FF);
            addRange(0x2190, 0x21FF);
            initialized = true;
        }
        return emojis;
    }

    struct EmojiEntry
    {
        String emoji;
        Vector<String> keywords;
    };

    static Vector<EmojiEntry> const& getEmojiKeywords()
    {
        static Vector<EmojiEntry> map = {
            {"🗂️", {"folder", "collection", "organize", "files"}},
            {"📁", {"folder", "directory", "files"}},
            {"🔎", {"search", "find", "smart"}},
            {"⭐", {"star", "favorite", "fav"}},
            {"📦", {"package", "box", "archive"}},
            {"🧠", {"ai", "brain", "model"}},
            {"❤️", {"heart", "love"}},
            {"🔖", {"bookmark", "tag"}},
            {"🖼️", {"image", "photo", "picture"}},
            {"🎵", {"music", "audio", "song"}},
            {"🎬", {"video", "movie"}},
        };
        return map;
    }

    CollectionsView::CollectionsView()
        : ToolView(UI::ViewLayoutFlags::ToolBar)
    {
    }

    CollectionsView::~CollectionsView() = default;

    bool CollectionsView::initialize()
    {
        collectionsService = tryGetService<CollectionsService>();
        return true;
    }

    void CollectionsView::finalize()
    {
    }

    void CollectionsView::update()
    {
    }

    void CollectionsView::renderToolBar()
    {
        // Keep dialog state persistent across frames; do not reset here

        if (ImGui::button("$(add) New Collection"))
        {
            auto windowService = MOSAIC_SERVICE(UI::IWindowService);
            UI::InputBoxOptions options;
            options.title = "New Collection";
            options.prompt = "Collection name";
            options.modal = true;
            options.validation = [this](String const& input) -> UI::InputValidationResult
            {
                UI::InputValidationResult r;
                String const name = input;
                if (name.isEmpty())
                {
                    r.isValid = false;
                    r.errorMessage = "Name cannot be empty";
                    return r;
                }
                if (collectionsService != nullptr && collectionsService->nameExists(name))
                {
                    r.isValid = false;
                    r.errorMessage = "A collection with this name already exists";
                    return r;
                }
                r.isValid = true;
                return r;
            };
            auto thenable = windowService->showInputBox(options);
            if (thenable)
            {
                thenable->onResolve([this](String const& value)
                                    {
                                        if (collectionsService != nullptr)
                                        {
                                            collectionsService->addCollection(value);
                                        }
                                    });
            }
        }
        ImGui::sameLine();
        if (ImGui::button("$(add) New Smart Collection"))
        {
            editingSmart = false;
            editingSmartId.removeAll();
            smartRequest = Mosaic::Files::SearchRequest{};
            smartName.removeAll();
            auto windowService = MOSAIC_SERVICE(UI::IWindowService);
            UI::CustomDialogOptions options;
            options.title = "New Smart Collection";
            options.modal = true;
            options.minWidth = 640.0f;
            options.minHeight = 400.0f;

            auto content = [&]() -> bool
            {
                ImGui::textDisabled("Name");
                ImGui::sameLine();
                ImGui::setNextItemWidth(-1.0f);
                ImGui::inputTextWithHint("##smart_name", "Enter a unique name…", smartName);
                (void)Mosaic::UI::renderSearchCriteria(smartRequest);
                // Validation feedback
                bool const nameEmpty = smartName.isEmpty();
                bool const nameExists = collectionsService != nullptr && collectionsService->nameExists(smartName);
                if (nameEmpty || nameExists)
                {
                    ImGui::textColored(ImVec4(1, 0.3f, 0.3f, 1), nameEmpty ? "Name cannot be empty" : "A collection with this name already exists");
                }
                // Never close via content; only buttons can close
                return false;
            };

            Vector<UI::CustomDialogButton> buttons;
            buttons.append(UI::CustomDialogButton{
                .text = "Cancel", .isPrimary = false, .isCloseAffordance = true, .action = []() -> Optional<String>
                {
                    return makeOptional<String>("cancel");
                }});
            buttons.append(UI::CustomDialogButton{
                .text = "Save", .isPrimary = true, .isCloseAffordance = false, .action = [this]() -> Optional<String>
                {
                    // Validation again
                    if (smartName.isEmpty())
                    {
                        return nilOption;
                    }
                    if (collectionsService != nullptr && collectionsService->nameExists(smartName))
                    {
                        return nilOption;
                    }
                    return makeOptional<String>("ok");
                }});

            auto thenable = windowService->showCustomDialog(options, [content](ImVec2 const&) -> bool
                                                            {
                                                                return content();
                                                            },
                                                            buttons);
            if (thenable)
            {
                thenable->onResolve([this](String const& result)
                                    {
                                        if (result == "ok" && collectionsService != nullptr)
                                        {
                                            collectionsService->addSmartCollection(smartName);
                                            collectionsService->setSmartQuery(smartName, smartRequest);
                                            collectionsService->save();
                                        }
                                    });
            }
        }
        ImGui::sameLine();
        if (ImGui::button("$(refresh) Refresh"))
        {
        }

        // Note: Edit flow handled from context menu below via the same window service dialog
    }

    void CollectionsView::renderContent()
    {
        if (collectionsService == nullptr)
        {
            ImGui::textDisabled("Collections service unavailable");
            return;
        }

        auto const& items = collectionsService->getAll();
        if (items.isEmpty())
        {
            ImGui::textDisabled("No collections yet");
            return;
        }

        if (ImGui::beginTable("collectionsTable", 2, ImGui::TableFlags::Resizable | ImGui::TableFlags::RowBg | ImGui::TableFlags::ScrollY | ImGui::TableFlags::ContextMenuInBody | ImGui::TableFlags::Sortable))
        {
            ImGui::tableSetupColumn("Name", ImGui::TableColumnFlags::WidthStretch);
            ImGui::tableSetupColumn("Type", ImGui::TableColumnFlags::WidthFixed, 160.0f);
            ImGui::tableHeadersRow();

            // Build display order (default: by name ascending)
            Vector<size_t> order(items.getCount());

            for (size_t i = 0; i < items.getCount(); ++i)
            {
                order[i] = i;
            }
            auto ciLess = [&](size_t ia, size_t ib)
            {
                auto const& nameA = items[ia].name;
                auto const& nameB = items[ib].name;
                return std::lexicographical_compare(nameA.begin(), nameA.end(), nameB.begin(), nameB.end(), [](unsigned char x, unsigned char y)
                                                    {
                                                        return std::tolower(x) < std::tolower(y);
                                                    });
            };
            std::sort(order.begin(), order.end(), ciLess);

            if (auto* sortSpecs = ImGui::TableGetSortSpecs())
            {
                if (sortSpecs->SpecsCount > 0)
                {
                    auto const& s = sortSpecs->Specs[0];
                    bool asc = (s.SortDirection == ImGuiSortDirection_Ascending);

                    if (s.ColumnIndex == 0)
                    {
                        std::sort(order.begin(), order.end(), [&](size_t a, size_t b)
                                  {
                                      return asc ? ciLess(a, b) : ciLess(b, a);
                                  });
                    }
                    else if (s.ColumnIndex == 1)
                    {
                        auto typeKey = [&](size_t idx)
                        {
                            return items[idx].type == CollectionType::SmartCollection ? 1 : 0;
                        };
                        std::sort(order.begin(), order.end(), [&](size_t a, size_t b)
                                  {
                                      int ta = typeKey(a), tb = typeKey(b);
                                      if (ta != tb)
                                      {
                                          return asc ? (ta < tb) : (tb < ta);
                                      }
                                      return asc ? ciLess(a, b) : ciLess(b, a);
                                  });
                    }
                }
            }

            for (size_t oi = 0; oi < order.getCount(); ++oi)
            {
                size_t i = order[oi];
                auto const& it = items[i];
                ImGui::tableNextRow();
                ImGui::tableSetColumnIndex(0);
                ImGui::pushID(static_cast<int>(i));
                bool isSel = (selectedIndex == static_cast<int>(i));
                bool activated = ImGui::selectable("##row", isSel, ImGui::SelectableFlags::SpanAllColumns | ImGui::SelectableFlags::AllowDoubleClick);
                (void)activated;
                bool leftClicked = ImGui::isItemClicked(ImGui::MouseButton::Left);
                bool rightClicked = ImGui::isItemClicked(ImGui::MouseButton::Right);
                if (leftClicked || rightClicked)
                {
                    selectedIndex = static_cast<int>(i);
                }

                if (it.type == CollectionType::Collection)
                {
                    if (ImGui::beginDragDropTarget())
                    {
                        // Preview: determine validity and draw visual feedback
                        bool payloadHasPeek = (ImGui::acceptDragDropPayload("MOSAIC_FILE_PATHS", ImGui::DragDropFlags::AcceptPeekOnly) != nullptr);
                        bool allAreFiles = false;
                        if (payloadHasPeek)
                        {
                            ImGuiPayload const* peek = ImGui::getDragDropPayload();

                            if (peek != nullptr && peek->Data != nullptr && peek->DataSize > 0)
                            {
                                String data(static_cast<char const*>(peek->Data), static_cast<size_t>(peek->DataSize));
                                Vector<String> paths;
                                size_t start = 0;
                                while (start < data.getCount())
                                {
                                    size_t pos = data.findFirstOf('\n', start);
                                    String line = data.substring(start, pos == String::InvalidIndex ? String::InvalidIndex : pos - start);
                                    if (!line.isEmpty())
                                    {
                                        if (!line.isEmpty() && line.back() == '\0')
                                        {
                                            line.removeLast();
                                        }
                                        paths.append(std::move(line));
                                    }
                                    if (pos == String::InvalidIndex)
                                    {
                                        break;
                                    }
                                    start = pos + 1;
                                }
                                allAreFiles = !paths.isEmpty();
                                for (auto const& p : paths)
                                {
                                    if (!std::filesystem::is_regular_file(std::string(p)))
                                    {
                                        allAreFiles = false;
                                        break;
                                    }
                                }
                                if (!allAreFiles)
                                {
                                    auto dc = ImGui::getForegroundDrawContext();
                                    ImVec2 pos = ImGui::getMousePos();
                                    ImU32 color = ImGui::getColorU32(ImVec4(1.0f, 0.25f, 0.25f, 1.0f));
                                    dc.addText(ImVec2(pos.x + 12.0f, pos.y + 12.0f), color, "$(circle-slash)");
                                }
                            }
                        }
                        // Accept on delivery only if ALL are files
                        if (allAreFiles && ImGui::acceptDragDropPayload("MOSAIC_FILE_PATHS") != nullptr)
                        {
                            ImGuiPayload const* payload = ImGui::getDragDropPayload();

                            if (payload != nullptr && payload->Data != nullptr && payload->DataSize > 0)
                            {
                                String data(static_cast<char const*>(payload->Data), static_cast<size_t>(payload->DataSize));
                                Vector<String> paths;
                                size_t start = 0;
                                while (start < data.getCount())
                                {
                                    size_t pos = data.findFirstOf('\n', start);
                                    String line = data.substring(start, pos == String::InvalidIndex ? String::InvalidIndex : pos - start);
                                    if (!line.isEmpty())
                                    {
                                        if (!line.isEmpty() && line.back() == '\0')
                                        {
                                            line.removeLast();
                                        }
                                        paths.append(std::move(line));
                                    }
                                    if (pos == String::InvalidIndex)
                                    {
                                        break;
                                    }
                                    start = pos + 1;
                                }
                                bool hasPaths = !paths.isEmpty();
                                if (hasPaths && collectionsService != nullptr)
                                {
                                    collectionsService->addFilesToCollection(it.id, paths);
                                    collectionsService->save();
                                }
                            }
                        }
                        ImGui::endDragDropTarget();
                    }
                }
                if (ImGui::beginPopupContextItem())
                {
                    if (ImGui::menuItem("Rename…"))
                    {
                        auto windowService = MOSAIC_SERVICE(UI::IWindowService);
                        UI::InputBoxOptions options;
                        options.title = "Rename Collection";
                        options.prompt = "New name";
                        options.value = it.name;
                        options.modal = true;
                        options.validation = [this, current = it.name](String const& input) -> UI::InputValidationResult
                        {
                            UI::InputValidationResult r;
                            String const name = input;

                            if (name.isEmpty())
                            {
                                r.isValid = false;
                                r.errorMessage = "Name cannot be empty";
                                return r;
                            }
                            if (name != current && collectionsService != nullptr && collectionsService->nameExists(name))
                            {
                                r.isValid = false;
                                r.errorMessage = "A collection with this name already exists";
                                return r;
                            }
                            r.isValid = true;
                            return r;
                        };
                        auto thenable = windowService->showInputBox(options);
                        if (thenable)
                        {
                            thenable->onResolve([this, current = it.name, id = it.id](String const& newName)
                                                {
                                                    if (newName.isEmpty())
                                                    {
                                                        return;
                                                    }
                                                    if (newName == current)
                                                    {
                                                        return;
                                                    }
                                                    if (collectionsService != nullptr && collectionsService->nameExists(newName))
                                                    {
                                                        return;
                                                    }
                                                    collectionsService->rename(id, newName);
                                                    collectionsService->save();
                                                });
                        }
                    }

                    if (ImGui::menuItem("Set Icon…"))
                    {
                        auto windowService = MOSAIC_SERVICE(UI::IWindowService);
                        UI::CustomDialogOptions options;
                        options.title = "Choose Emoji";
                        options.modal = true;
                        options.minWidth = 520.0f;
                        options.minHeight = 420.0f;
                        options.maxWidthFraction = 0.6f;
                        options.maxHeightFraction = 0.6f;
                        options.autoResize = false;

                        String chosenEmoji = it.icon;
                        String searchText;

                        auto content = [&]() -> bool
                        {
                            ImGui::textDisabled("Search");
                            ImGui::sameLine();
                            ImGui::setNextItemWidth(-1.0f);
                            ImGui::inputTextWithHint("##emoji_search", "Type to filter…", searchText);

                            ImGui::separator();

                            ImVec2 contentSize = ImGui::getContentSize();
                            {
                                ImGui::WithChild grid("##emoji_grid", ImVec2(contentSize.x, contentSize.y - 100.0f));
                                if (grid)
                                {
                                    float const cell = 36.0f;
                                    int cols = std::max(1, static_cast<int>(contentSize.x / (cell + ImGui::getStyle().ItemSpacing.x)));
                                    int col = 0;
                                    auto& all = getEmojiCatalog();
                                    auto const& keywordMap = getEmojiKeywords();

                                    String search = searchText;
                                    for (auto& c : search)
                                    {
                                        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                                    }

                                    auto matchesKeyword = [&](String const& e) -> bool
                                    {
                                        if (search.isEmpty())
                                        {
                                            return true;
                                        }
                                        for (auto const& entry : keywordMap)
                                        {
                                            if (entry.emoji == e)
                                            {
                                                for (auto const& kw : entry.keywords)
                                                {
                                                    if (kw.findFirst(search) != String::InvalidIndex)
                                                    {
                                                        return true;
                                                    }
                                                }
                                            }
                                        }
                                        return false;
                                    };

                                    for (size_t idx = 0; idx < all.getCount(); ++idx)
                                    {
                                        String const& e = all[idx];
                                        if (!search.isEmpty())
                                        {
                                            if (e.findFirst(search) == String::InvalidIndex && !matchesKeyword(e))
                                            {
                                                continue;
                                            }
                                        }
                                        if (ImGui::button(e, ImVec2(cell, cell)))
                                        {
                                            chosenEmoji = e;
                                        }
                                        if (++col >= cols)
                                        {
                                            col = 0;
                                        }
                                        else
                                        {
                                            ImGui::sameLine();
                                        }
                                    }
                                }
                            }

                            ImGui::separator();
                            ImGui::textDisabled("Selected:");
                            ImGui::sameLine();
                            ImGui::text(chosenEmoji.isEmpty() ? "(none)" : chosenEmoji);
                            return false;
                        };

                        Vector<UI::CustomDialogButton> buttons;
                        buttons.append(UI::CustomDialogButton{.text = "Cancel", .isPrimary = false, .isCloseAffordance = true, .action = []() -> Optional<String>
                                                              {
                                                                  return makeOptional<String>("cancel");
                                                              }});
                        buttons.append(UI::CustomDialogButton{.text = "Select", .isPrimary = true, .isCloseAffordance = false, .action = [&]() -> Optional<String>
                                                              {
                                                                  if (chosenEmoji.isEmpty())
                                                                  {
                                                                      return nilOption;
                                                                  }
                                                                  return makeOptional<String>(chosenEmoji);
                                                              }});

                        auto thenable = windowService->showCustomDialog(options, [content](ImVec2 const&) -> bool
                                                                        {
                                                                            return content();
                                                                        },
                                                                        buttons);
                        if (thenable)
                        {
                            thenable->onResolve([this, id = it.id](String const& value)
                                                {
                                                    if (!value.isEmpty() && collectionsService != nullptr)
                                                    {
                                                        collectionsService->setIcon(id, value);
                                                        collectionsService->save();
                                                    }
                                                });
                        }
                    }

                    if (!it.icon.isEmpty())
                    {
                        if (ImGui::menuItem("Clear Icon"))
                        {
                            if (collectionsService != nullptr)
                            {
                                collectionsService->setIcon(it.id, String());
                                collectionsService->save();
                            }
                        }
                    }

                    if (it.type == CollectionType::SmartCollection)
                    {
                        if (ImGui::menuItem("Edit Criteria…"))
                        {
                            editingSmart = true;
                            editingSmartId = it.id;
                            smartName = it.name;
                            smartRequest = it.query;
                            auto windowService = MOSAIC_SERVICE(UI::IWindowService);
                            UI::CustomDialogOptions options;
                            options.title = "Edit Smart Collection";
                            options.modal = true;
                            options.minWidth = 640.0f;
                            options.minHeight = 400.0f;
                            auto content = [&]() -> bool
                            {
                                ImGui::textDisabled("Name");
                                ImGui::sameLine();
                                ImGui::setNextItemWidth(-1.0f);
                                ImGui::inputTextWithHint("##smart_name", "Enter a unique name…", smartName);
                                (void)Mosaic::UI::renderSearchCriteria(smartRequest);
                                bool const nameEmpty = smartName.isEmpty();
                                bool const nameExists = collectionsService != nullptr && smartName != editingSmartId && collectionsService->nameExists(smartName);
                                if (nameEmpty || nameExists)
                                {
                                    ImGui::textColored(ImVec4(1, 0.3f, 0.3f, 1), nameEmpty ? "Name cannot be empty" : "A collection with this name already exists");
                                }
                                // Never close via content; only buttons can close
                                return false;
                            };
                            Vector<UI::CustomDialogButton> buttons;
                            buttons.append(UI::CustomDialogButton{.text = "Cancel", .isPrimary = false, .isCloseAffordance = true, .action = []() -> Optional<String>
                                                                  {
                                                                      return makeOptional<String>("cancel");
                                                                  }});
                            buttons.append(UI::CustomDialogButton{.text = "Save", .isPrimary = true, .isCloseAffordance = false, .action = [this]() -> Optional<String>
                                                                  {
                                                                      if (smartName.isEmpty())
                                                                      {
                                                                          return nilOption;
                                                                      }
                                                                      if (collectionsService != nullptr && smartName != editingSmartId && collectionsService->nameExists(smartName))
                                                                      {
                                                                          return nilOption;
                                                                      }
                                                                      return makeOptional<String>("ok");
                                                                  }});
                            auto thenable = windowService->showCustomDialog(options, [content](ImVec2 const&) -> bool
                                                                            {
                                                                                return content();
                                                                            },
                                                                            buttons);

                            if (thenable)
                            {
                                thenable->onResolve([this](String const& result)
                                                    {
                                                        if (result == "ok" && collectionsService != nullptr)
                                                        {
                                                            if (smartName != editingSmartId)
                                                            {
                                                                collectionsService->rename(editingSmartId, smartName);
                                                                editingSmartId = smartName;
                                                            }
                                                            collectionsService->setSmartQuery(editingSmartId, smartRequest);
                                                        }
                                                    });
                            }
                        }
                    }

                    if (ImGui::menuItem("Delete"))
                    {
                        collectionsService->removeById(it.id);
                        collectionsService->save();
                        if (selectedIndex >= static_cast<int>(items.getCount()))
                        {
                            selectedIndex = static_cast<int>(items.isEmpty() ? -1 : items.getCount() - 1);
                        }
                    }
                    ImGui::endPopup();
                }
                ImGui::sameLine();
                String icon = it.icon.isEmpty() ? ((it.type == CollectionType::SmartCollection) ? "🔎" : "🗂️") : it.icon;
                String const baseLabel = icon + String(" ") + it.name;
                ImGui::text(baseLabel);
                if (it.type == CollectionType::Collection)
                {
                    ImGui::sameLine();
                    ImGui::textColoredFormat(ImGui::getStyleColorVec4(ImGui::Color::TextDisabled), " ({})", it.paths.getCount());
                }
                ImGui::popID();
                ImGui::tableSetColumnIndex(1);
                ImGui::text(it.type == CollectionType::Collection ? "Collection" : "Smart Collection");
            }

            ImGui::endTable();
        }
    }

    void CollectionsView::registerViewSettings(UI::ViewSettings& settings)
    {
        settings.registerKey<int>("selectedIndex", -1);
    }

    void CollectionsView::saveViewState(UI::ViewSettings const& settings) const
    {
        (void)settings;
    }

    void CollectionsView::loadViewState(UI::ViewSettings const& settings)
    {
        selectedIndex = settings.tryGet<int>("selectedIndex", -1);
    }
}
