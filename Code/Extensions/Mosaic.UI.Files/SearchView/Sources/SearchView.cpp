#include "SearchView.hpp"

#include "FileService.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Storage/Platform/PlatformFileSystem.hpp"
#include "Mosaic/UI/ImGuiFunctions.hpp"

namespace Mosaic
{
    SearchView::SearchView()
        : ToolView(UI::ViewLayoutFlags::ToolBar)
    {
    }

    SearchView::~SearchView()
    {
        stopSearch();
    }

    bool SearchView::initialize()
    {
        fileService = MOSAIC_SERVICE(UI::FileService);
        fileSystem = std::make_unique<PlatformFileSystem>();
        fileSearcher = std::make_unique<Mosaic::Files::PlatformFileSearcher>();
        loadingSpinner = LoadingSpinner(SpinnerStyle::RotatingDots);
        return true;
    }

    void SearchView::finalize()
    {
        stopSearch();
        results.removeAll();
    }

    void SearchView::update()
    {
    }

    bool SearchView::refresh()
    {
        if (!sourcePath.isEmpty())
        {
            startSearch();
            return true;
        }
        return false;
    }

    void SearchView::registerViewSettings(UI::ViewSettings& settings)
    {
        settings.registerKey<String>("history/json", String());
        settings.registerKey<int>("history/max", static_cast<int>(maxHistory));
        settings.registerKey<String>("last/json", String());
    }

    void SearchView::saveViewState(UI::ViewSettings const& settings) const
    {
        // Serialize history & last state to JSON
        nlohmann::json j = nlohmann::json::array();
        for (auto const& entry : history)
        {
            nlohmann::json cj = nlohmann::json::array();

            for (auto const& c : entry.criteria)
            {
                cj.push_back({
                    {"field", static_cast<int>(c.field)},
                    {"op", static_cast<int>(c.op)},
                    {"value", c.value},
                });
            }
            j.push_back({
                {"sourcePath", entry.sourcePath},
                {"includeSubfolders", entry.includeSubfolders},
                {"matchMode", static_cast<int>(entry.matchMode)},
                {"criteria", cj},
            });
        }
        settings.set<String>("history/json", j.dump());
        settings.set<int>("history/max", static_cast<int>(maxHistory));
        {
            nlohmann::json last = {
                {"sourcePath", sourcePath},
                {"includeSubfolders", includeSubfolders},
                {"matchMode", static_cast<int>(matchMode)},
            };
            nlohmann::json cc = nlohmann::json::array();

            for (auto const& c : criteria)
            {
                cc.push_back({{"field", static_cast<int>(c.field)}, {"op", static_cast<int>(c.op)}, {"value", c.value}});
            }
            last["criteria"] = cc;
            settings.set<String>("last/json", last.dump());
        }
    }

    void SearchView::loadViewState(UI::ViewSettings const& settings)
    {
        maxHistory = static_cast<size_t>(settings.tryGet<int>("history/max", static_cast<int>(maxHistory)));
        String jsonStr = settings.tryGet<String>("history/json", String());
        if (jsonStr.isEmpty())
        {
            // Restore last state if present
            String lastStr = settings.tryGet<String>("last/json", String());
            if (!lastStr.isEmpty())
            {
                try
                {
                    nlohmann::json last = nlohmann::json::parse(lastStr);
                    sourcePath = last.value("sourcePath", String());
                    includeSubfolders = last.value("includeSubfolders", includeSubfolders);
                    matchMode = static_cast<SearchMatchMode>(last.value("matchMode", static_cast<int>(matchMode)));
                    criteria.removeAll();

                    for (auto const& it : last["criteria"])
                    {
                        SearchCriterion c;
                        c.field = static_cast<SearchCriterion::Field>(it.value("field", 0));
                        c.op = static_cast<SearchCriterion::Operator>(it.value("op", 0));
                        c.value = it.value("value", String());
                        criteria.append(std::move(c));
                    }
                }
                catch (std::exception const&)
                {
                }
            }

            return;
        }
        try
        {
            nlohmann::json j = nlohmann::json::parse(jsonStr);
            history.removeAll();

            for (auto const& obj : j)
            {
                SearchState state;
                state.sourcePath = obj.value("sourcePath", String());
                state.includeSubfolders = obj.value("includeSubfolders", true);
                state.matchMode = static_cast<SearchMatchMode>(obj.value("matchMode", 0));
                for (auto const& item : obj["criteria"])
                {
                    SearchCriterion c;
                    c.field = static_cast<SearchCriterion::Field>(item.value("field", 0));
                    c.op = static_cast<SearchCriterion::Operator>(item.value("op", 0));
                    c.value = item.value("value", String());
                    state.criteria.append(std::move(c));
                }
                if (!state.criteria.isEmpty())
                {
                    history.append(std::move(state));
                }
            }
        }
        catch (std::exception const&)
        {
        }
    }

    void SearchView::renderContent()
    {
        float const splitterThickness = 4.0f;
        ImVec2 const avail = ImGui::getContentSize();

        if (useVerticalSplit)
        {
            float const minLeft = 280.0f;
            float const minRight = 240.0f;
            leftWidth = std::min(std::max(leftWidth, minLeft), std::max(minLeft, avail.x - splitterThickness - minRight));
            float const rightW = std::max(minRight, avail.x - splitterThickness - leftWidth);

            if (showCriteriaPanel)
            {
                ImGui::beginChild("criteria", ImVec2(leftWidth, avail.y), ImGui::ChildFlags::None);
                renderCriteriaPanel();
                ImGui::endChild();

                ImGui::sameLine();
                ImGui::invisibleButton("##search_split", ImVec2(splitterThickness, avail.y));
                ImVec2 const splitMin = ImGui::GetItemRectMin();
                ImVec2 const splitMax = ImGui::GetItemRectMax();
                ImU32 splitCol = ImGui::getColorU32(ImGui::Color::Separator);
                ImGui::GetWindowDrawList()->AddRectFilled(splitMin, splitMax, splitCol);
                if (ImGui::isItemActive())
                {
                    float dx = ImGui::getIO().MouseDelta.x;
                    leftWidth = std::min(std::max(leftWidth + dx, minLeft), std::max(minLeft, avail.x - splitterThickness - minRight));
                }
                if (ImGui::isItemHovered())
                {
                    ImGui::setMouseCursor(ImGui::MouseCursor::ResizeEW);
                }

                ImGui::sameLine();
            }

            ImGui::beginChild("results", ImVec2(showCriteriaPanel ? rightW : avail.x, avail.y), ImGui::ChildFlags::None);
            renderResultsPanel();
            ImGui::endChild();
        }
        else
        {
            float const minTop = 160.0f;
            float const minBottom = 160.0f;
            topHeight = std::min(std::max(topHeight, minTop), std::max(minTop, avail.y - splitterThickness - minBottom));
            float const bottomH = std::max(minBottom, avail.y - splitterThickness - topHeight);

            if (showCriteriaPanel)
            {
                ImGui::beginChild("criteria", ImVec2(avail.x, topHeight), ImGui::ChildFlags::None);
                renderCriteriaPanel();
                ImGui::endChild();

                ImGui::invisibleButton("##search_split_h", ImVec2(avail.x, splitterThickness));
                ImVec2 const splitMin = ImGui::GetItemRectMin();
                ImVec2 const splitMax = ImGui::GetItemRectMax();
                ImU32 splitCol = ImGui::getColorU32(ImGui::Color::Separator);
                ImGui::GetWindowDrawList()->AddRectFilled(splitMin, splitMax, splitCol);
                if (ImGui::isItemActive())
                {
                    float dy = ImGui::getIO().MouseDelta.y;
                    topHeight = std::min(std::max(topHeight + dy, minTop), std::max(minTop, avail.y - splitterThickness - minBottom));
                }
                if (ImGui::isItemHovered())
                {
                    ImGui::setMouseCursor(ImGui::MouseCursor::ResizeNS);
                }
            }

            ImGui::beginChild("results", ImVec2(avail.x, showCriteriaPanel ? bottomH : avail.y), ImGui::ChildFlags::None);
            renderResultsPanel();
            ImGui::endChild();
        }
    }

    void SearchView::renderToolBar()
    {
        // Primary actions on the left
        bool const searching = isSearching.load();
        bool canSearch = !sourcePath.isEmpty() && hasValidCriteria() && !searching;
        ImGui::beginDisabled(!canSearch);
        if (ImGui::button("$(search) Find"))
        {
            startSearch();
        }
        ImGui::endDisabled();
        ImGui::sameLine(0.0f, ImGui::getStyle().ItemInnerSpacing.x);
        if (searching)
        {
            if (ImGui::button("$(search-stop) Stop"))
            {
                stopSearch();
            }
        }
        ImGui::sameLine();

        if (ImGui::button("$(refresh) Refresh"))
        {
            refresh();
        }
        ImGui::sameLine();

        // Toggle show/hide criteria (after Refresh)
        if (showCriteriaPanel)
        {
            if (ImGui::button("$(eye) Hide Criteria"))
            {
                showCriteriaPanel = false;
            }
        }
        else
        {
            if (ImGui::button("$(eye-closed) Show Criteria"))
            {
                showCriteriaPanel = true;
            }
        }
        ImGui::sameLine(0.0f, ImGui::getStyle().ItemInnerSpacing.x);

        // Layout combo (fixed preview width)
        int layoutIndex = useVerticalSplit ? 0 : 1;
        ImGui::setNextItemWidth(120.0f);
        if (ImGui::beginCombo("##layout", layoutIndex == 0 ? "Vertical" : "Horizontal"))
        {
            bool vsel = (layoutIndex == 0);
            if (ImGui::selectable("Vertical", vsel))
            {
                useVerticalSplit = true;
            }
            bool hsel = (layoutIndex == 1);
            if (ImGui::selectable("Horizontal", hsel))
            {
                useVerticalSplit = false;
            }
            ImGui::endCombo();
        }

        ImGui::sameLine(0.0f, ImGui::getStyle().ItemInnerSpacing.x);
        if (ImGui::button("$(add) New Search"))
        {
            clearSearch();
        }

        ImGui::sameLine(0.0f, ImGui::getStyle().ItemInnerSpacing.x);
        // History dropdown button with fixed-width entries and clear-all
        historyDropdownButton.render(
            "SearchHistoryPopup",
            []() -> bool
            {
                return ImGui::button("History $(chevron-down)");
            },
            [this]()
            {
                float const itemWidth = 360.0f;
                if (history.isEmpty())
                {
                    ImGui::textDisabled("No history");
                }
                else
                {
                    for (size_t i = 0; i < history.getCount(); ++i)
                    {
                        ImGui::pushID(static_cast<int>(i));
                        auto const& entry = history[i];
                        String label = entry.criteria.isEmpty() ? String("(empty)") : entry.criteria.front().value;
                        size_t const maxPreview = 48;

                        if (label.getCount() > maxPreview)
                        {
                            label = label.substring(0, maxPreview - 1) + "…";
                        }

                        ImGui::PushItemWidth(itemWidth);
                        bool const chosen = ImGui::selectable(label.asPointer(), false, ImGui::SelectableFlags::SpanAllColumns, ImVec2(itemWidth, 0));
                        ImGui::PopItemWidth();

                        if (chosen)
                        {
                            sourcePath = entry.sourcePath;
                            includeSubfolders = entry.includeSubfolders;
                            matchMode = entry.matchMode;
                            criteria = entry.criteria;
                            historyDropdownButton.closeDropdown();
                            ImGui::popID();
                            break;
                        }

                        ImGui::sameLine();

                        if (ImGui::smallButton("$(trash)##hist_del"))
                        {
                            history.removeAt(history.begin() + static_cast<long>(i));
                            ImGui::popID();
                            break;
                        }

                        ImGui::popID();
                    }
                }

                ImGui::Separator();

                ImGui::pushStyleColor(ImGui::Color::Text, ImGui::getColorU32(ImGui::Color::TextDisabled));
                if (ImGui::button("Clear All"))
                {
                    history.removeAll();
                    historyDropdownButton.closeDropdown();
                }
                ImGui::popStyleColor();
            });

        ImGui::sameLine();
    }

    void SearchView::renderCriteriaPanel()
    {
        using Field = SearchCriterion::Field;
        using Op = SearchCriterion::Operator;
        bool submitRequested = false;

        if (ImGui::collapsingHeader("Source", ImGui::TreeNodeFlags::DefaultOpen | ImGui::TreeNodeFlags::Framed | ImGui::TreeNodeFlags::SpanAvailWidth))
        {
            ImGui::textDisabled("Look in");
            ImGui::sameLine();

            float const avail = ImGui::getContentSize().x;
            ImVec2 const txt = ImGui::measureText("...");
            float const pad = ImGui::getStyle().FramePadding.x * 2.0f;
            float const spacing = ImGui::getStyle().ItemSpacing.x;
            float const btnW = txt.x + pad;

            ImGui::setNextItemWidth(std::max(50.0f, avail - (btnW + spacing)));
            ImGui::inputText("##sourcePath", sourcePath);
            ImGui::sameLine();

            if (ImGui::button("..."))
            {
                if (auto* system = MOSAIC_SERVICE(SystemService))
                {
                    String path = system->showSelectDirectoryDialog("Select Folder", sourcePath);

                    if (!path.isEmpty())
                    {
                        sourcePath = path;
                    }
                }
            }
        }

        if (ImGui::collapsingHeader("Criteria", ImGui::TreeNodeFlags::DefaultOpen | ImGui::TreeNodeFlags::Framed | ImGui::TreeNodeFlags::SpanAvailWidth))
        {
            if (criteria.isEmpty())
            {
                SearchCriterion c;
                c.field = SearchCriterion::Field::Filename;
                c.type = SearchCriterion::ValueType::String;
                c.op = SearchCriterion::Operator::Contains;
                c.value.removeAll();
                criteria.append(std::move(c));
            }

            if (ImGui::beginTable("criteriaTable", 4, ImGui::TableFlags::Resizable | ImGui::TableFlags::SizingStretchProp | ImGui::TableFlags::RowBg))
            {
                ImGui::tableSetupColumn("Field", ImGui::TableColumnFlags::WidthFixed, 300.0f);
                ImGui::tableSetupColumn("Operator", ImGui::TableColumnFlags::WidthFixed, 300.0f);
                ImGui::tableSetupColumn("Value", ImGui::TableColumnFlags::WidthStretch);
                ImGui::tableSetupColumn("Actions", ImGui::TableColumnFlags::WidthFixed, 100.0f);

                for (usize i = 0; i < criteria.getCount(); ++i)
                {
                    ImGui::pushID(static_cast<int>(i));
                    auto& c = criteria[i];
                    ImGui::tableNextRow();

                    // Field
                    ImGui::tableSetColumnIndex(0);
                    ImGui::setNextItemWidth(-1.0f);

                    auto fieldToLabel = [](Field f)
                    {
                        switch (f)
                        {
                            case Field::None:
                                return "Select field";
                            case Field::Filename:
                                return "Filename";
                            case Field::FileType:
                                return "File Type";
                            case Field::FileSize:
                                return "File Size";
                            case Field::ModifiedDate:
                                return "Modified Date";
                            case Field::DocumentType:
                                return "Document Type";
                        }

                        return "Select field";
                    };

                    if (ImGui::beginCombo("##field", fieldToLabel(c.field)))
                    {
                        auto isNumericOp = [](Op op)
                        {
                            return op == Op::IsLessThan || op == Op::IsGreaterThan || op == Op::IsLessOrEqual || op == Op::IsGreaterOrEqual;
                        };

                        auto coerceForType = [&](SearchCriterion::ValueType newType)
                        {
                            c.type = newType;

                            if (newType == SearchCriterion::ValueType::Number)
                            {
                                if (!isNumericOp(c.op) && c.op != Op::Equals && c.op != Op::NotEquals)
                                {
                                    c.op = Op::IsGreaterThan;
                                }
                            }
                            else if (newType == SearchCriterion::ValueType::Date)
                            {
                                if (!isNumericOp(c.op) && c.op != Op::Equals && c.op != Op::NotEquals)
                                {
                                    c.op = Op::IsGreaterThan;
                                }
                            }
                            else
                            {
                                if (isNumericOp(c.op))
                                {
                                    c.op = Op::Contains;
                                }
                            }
                        };

                        if (ImGui::selectable("Filename", c.field == Field::Filename))
                        {
                            c.field = Field::Filename;
                            coerceForType(SearchCriterion::ValueType::String);
                        }

                        if (ImGui::selectable("File Type", c.field == Field::FileType))
                        {
                            c.field = Field::FileType;
                            coerceForType(SearchCriterion::ValueType::String);
                        }

                        if (ImGui::selectable("File Size", c.field == Field::FileSize))
                        {
                            c.field = Field::FileSize;
                            coerceForType(SearchCriterion::ValueType::Number);
                        }

                        if (ImGui::selectable("Modified Date", c.field == Field::ModifiedDate))
                        {
                            c.field = Field::ModifiedDate;
                            coerceForType(SearchCriterion::ValueType::Date);
                        }
                        ImGui::endCombo();
                    }

                    // Operator
                    ImGui::tableSetColumnIndex(1);

                    // Build operator label and menu based on value type
                    auto opToLabel = [](Op v) -> char const*
                    {
                        switch (v)
                        {
                            case Op::Contains:
                                return "contains";
                            case Op::Equals:
                                return "equals";
                            case Op::NotEquals:
                                return "does not equal";
                            case Op::StartsWith:
                                return "starts with";
                            case Op::EndsWith:
                                return "ends with";
                            case Op::IsGreaterThan:
                                return "is greater than";
                            case Op::IsLessThan:
                                return "is less than";
                            case Op::IsGreaterOrEqual:
                                return "is greater than or equal to";
                            case Op::IsLessOrEqual:
                                return "is less than or equal to";
                        }

                        return "";
                    };

                    char const* opLabel = opToLabel(c.op);
                    ImGui::setNextItemWidth(-1.0f);

                    if (ImGui::beginCombo("##op", opLabel))
                    {
                        if (c.type == SearchCriterion::ValueType::String)
                        {
                            if (ImGui::selectable("equals", c.op == Op::Equals))
                            {
                                c.op = Op::Equals;
                            }

                            if (ImGui::selectable("does not equal", c.op == Op::NotEquals))
                            {
                                c.op = Op::NotEquals;
                            }

                            if (ImGui::selectable("contains", c.op == Op::Contains))
                            {
                                c.op = Op::Contains;
                            }

                            if (ImGui::selectable("starts with", c.op == Op::StartsWith))
                            {
                                c.op = Op::StartsWith;
                            }

                            if (ImGui::selectable("ends with", c.op == Op::EndsWith))
                            {
                                c.op = Op::EndsWith;
                            }
                        }
                        else
                        {
                            if (ImGui::selectable("equals", c.op == Op::Equals))
                            {
                                c.op = Op::Equals;
                            }
                            if (ImGui::selectable("does not equal", c.op == Op::NotEquals))
                            {
                                c.op = Op::NotEquals;
                            }
                            if (ImGui::selectable("is less than", c.op == Op::IsLessThan))
                            {
                                c.op = Op::IsLessThan;
                            }
                            if (ImGui::selectable("is less than or equal to", c.op == Op::IsLessOrEqual))
                            {
                                c.op = Op::IsLessOrEqual;
                            }
                            if (ImGui::selectable("is greater than", c.op == Op::IsGreaterThan))
                            {
                                c.op = Op::IsGreaterThan;
                            }
                            if (ImGui::selectable("is greater than or equal to", c.op == Op::IsGreaterOrEqual))
                            {
                                c.op = Op::IsGreaterOrEqual;
                            }
                        }
                        ImGui::endCombo();
                    }

                    // Value
                    ImGui::tableSetColumnIndex(2);
                    ImGui::setNextItemWidth(-1.0f);

                    if (c.type == SearchCriterion::ValueType::Number)
                    {
                        ImGui::InputTextFlags flags = ImGui::InputTextFlags::EnterReturnsTrue | ImGui::InputTextFlags::CharsDecimal;
                        if (ImGui::inputText("##value_num", c.value, flags))
                        {
                            submitRequested = true;
                        }
                    }
                    else if (c.type == SearchCriterion::ValueType::Date)
                    {
                        ImGui::InputTextFlags flags = ImGui::InputTextFlags::EnterReturnsTrue;
                        if (ImGui::inputTextWithHint("##value_date", "yyyy/mm/dd", c.value, flags))
                        {
                            submitRequested = true;
                        }
                    }
                    else
                    {
                        if (ImGui::inputText("##value_str", c.value, ImGui::InputTextFlags::EnterReturnsTrue))
                        {
                            submitRequested = true;
                        }
                    }

                    // Actions
                    ImGui::tableSetColumnIndex(3);

                    if (ImGui::smallButton("$(plus)##ins_"))
                    {
                        SearchCriterion nc;
                        nc.field = SearchCriterion::Field::None;
                        nc.type = SearchCriterion::ValueType::String;
                        nc.op = Op::Contains;
                        nc.value.removeAll();
                        criteria.insert(criteria.begin() + static_cast<long>(i + 1), std::move(nc));
                    }
                    ImGui::sameLine();
                    bool const canRemove = criteria.getCount() > 1;

                    if (!canRemove)
                    {
                        ImGui::beginDisabled(true);
                    }

                    if (ImGui::smallButton("$(trash)##del_"))
                    {
                        if (criteria.getCount() > 1)
                        {
                            criteria.removeAt(criteria.begin() + static_cast<long>(i));
                            ImGui::popID();
                            ImGui::tableNextRow();
                            --i;
                            continue;
                        }
                    }

                    if (!canRemove)
                    {
                        ImGui::endDisabled();
                    }

                    ImGui::popID();
                }

                ImGui::endTable();
            }

            if (ImGui::smallButton("$(plus) Add Criteria"))
            {
                criteria.append({});
            }
        }

        if (ImGui::collapsingHeader("Results", ImGui::TreeNodeFlags::DefaultOpen | ImGui::TreeNodeFlags::Framed | ImGui::TreeNodeFlags::SpanAvailWidth))
        {
            ImGui::textDisabled("Match");
            ImGui::sameLine();
            int mode = matchMode == SearchMatchMode::Any ? 0 : 1;
            ImGui::setNextItemWidth(220.0f);
            if (ImGui::beginCombo("##match", mode == 0 ? "If any criteria are met" : "If all criteria are met"))
            {
                bool any = (mode == 0);
                if (ImGui::selectable("If any criteria are met", any))
                {
                    matchMode = SearchMatchMode::Any;
                }
                bool all = (mode == 1);
                if (ImGui::selectable("If all criteria are met", all))
                {
                    matchMode = SearchMatchMode::All;
                }
                ImGui::endCombo();
            }
            ImGui::checkbox("Include All Subfolders", &includeSubfolders);
        }
        bool const searching = isSearching.load();
        bool canSearch = !sourcePath.isEmpty() && hasValidCriteria() && !searching;
        if (submitRequested && canSearch)
        {
            startSearch();
        }
        ImGui::beginDisabled(!canSearch);
        if (ImGui::button("$(search) Find"))
        {
            startSearch();
        }
        ImGui::endDisabled();
        ImGui::sameLine();
        if (searching)
        {
            if (ImGui::button("$(search-stop) Stop"))
            {
                stopSearch();
            }
            ImVec2 const pos = ImGui::getCursorScreenPos();
            float const h = ImGui::getTextLineHeight();
            ImVec2 center(pos.x + h * 0.75f, pos.y + h * 0.65f);
            loadingSpinner.update();
            loadingSpinner.render(center, h * 0.5f);
        }
    }
    void SearchView::clearSearch()
    {
        stopSearch();
        {
            std::scoped_lock lock(resultsMutex);
            results.removeAll();
            resultPathSet.removeAll();
        }

        sourcePath.removeAll();
        criteria.removeAll();

        {
            SearchCriterion c;
            c.field = SearchCriterion::Field::Filename;
            c.type = SearchCriterion::ValueType::String;
            c.op = SearchCriterion::Operator::Contains;
            c.value.removeAll();
            criteria.append(std::move(c));
        }
    }

    void SearchView::renderHistoryMenu()
    {
        if (ImGui::beginMenu("$(history) History"))
        {
            int idx = 0;

            for (auto const& entry : history)
            {
                String label = String("#") + StringUtilities::toString(++idx);
                if (!entry.criteria.isEmpty() && !entry.criteria[0].value.isEmpty())
                {
                    label += String(" — ") + entry.criteria[0].value;
                }
                if (ImGui::menuItem(label.asPointer()))
                {
                    sourcePath = entry.sourcePath;
                    includeSubfolders = entry.includeSubfolders;
                    matchMode = entry.matchMode;
                    criteria = entry.criteria;
                }
            }

            if (history.isEmpty())
            {
                ImGui::textDisabled("No history");
            }
            ImGui::endMenu();
        }
    }

    void SearchView::renderResultsPanel()
    {
        int count = 0;
        {
            std::scoped_lock lock(resultsMutex);
            count = static_cast<int>(results.getCount());
        }

        ImGui::textDisabledFormat("Results: {}", count);

        if (ImGui::beginTable("resultsTable", 3, ImGui::TableFlags::Resizable | ImGui::TableFlags::Sortable | ImGui::TableFlags::RowBg | ImGui::TableFlags::ScrollY))
        {
            ImGui::tableSetupColumn("Name", ImGui::TableColumnFlags::NoHide);
            ImGui::tableSetupColumn("Kind", ImGui::TableColumnFlags::WidthFixed, 100.0f);
            ImGui::tableSetupColumn("Path");
            ImGui::tableHeadersRow();

            std::scoped_lock lock(resultsMutex);

            for (int row = 0; row < static_cast<int>(results.getCount()); ++row)
            {
                auto const& file = results[row];

                ImGui::tableNextRow();
                ImGui::tableSetColumnIndex(0);

                // Render row selectable first to capture context and double-clicks
                ImGui::pushID(file.path.asPointer());
                ImVec2 const rowMin = ImGui::GetCursorScreenPos();
                float const textH = ImGui::getTextLineHeight();
                float const iconSize = textH;
                float x = rowMin.x + ImGui::getStyle().FramePadding.x;
                ImGui::SelectableFlags selFlags = ImGui::SelectableFlags::SpanAllColumns | ImGui::SelectableFlags::AllowDoubleClick;
                bool isSel = (selectedResultIndex == row);
                bool activated = ImGui::selectable("##row", isSel, selFlags);
                bool hoveredRow = ImGui::isItemHovered();

                // Drag should start immediately after the interactive row
                if (fileService != nullptr)
                {
                    Vector<int> noneIdx;
                    fileService->renderDragSourceForFiles(file, false, noneIdx, {file});
                }

                if (ImGui::isItemClicked(ImGui::MouseButton::Left))
                {
                    selectedResultIndex = row;
                }

                if (ImGui::isItemClicked(ImGui::MouseButton::Right))
                {
                    selectedResultIndex = row;
                    activeContextPath = file.path;
                    ImGui::openPopup("SearchContextMenu_" + StringUtilities::toString(row) + "_" + getId());
                }

                if (ImGui::beginPopup("SearchContextMenu_" + StringUtilities::toString(row) + "_" + getId()))
                {
                    fileService->renderFileContextMenu(getId());
                    ImGui::endPopup();
                    activeContextPath.removeAll();
                }

                // Overlay icon + text on top of the selectable row
                float const yCenter = rowMin.y + (textH - iconSize) * 0.5f;
                if (fileService != nullptr)
                {
                    ImGui::setCursorScreenPos(ImVec2(x, yCenter));
                    fileService->renderFileIcon(file, SystemIconSize::Small, iconSize);
                    x += iconSize + ImGui::getStyle().ItemSpacing.x;
                }
                ImVec2 const textPos(x, rowMin.y);
                ImGui::setCursorScreenPos(textPos);
                ImGui::text(file.name.asPointer());
                if (hoveredRow && fileService != nullptr)
                {
                    fileService->renderFileTooltip(file);
                }

                if (activated && ImGui::isMouseDoubleClicked(ImGui::MouseButton::Left))
                {
                    if (fileService != nullptr)
                    {
                        fileService->focusAndNavigateActiveFilesViewTo(file.isDirectory() ? file.path : fileSystem->getParentPath(file.path));
                    }
                }
                ImGui::popID();
                ImGui::tableSetColumnIndex(1);
                ImGui::text(file.isDirectory() ? "Directory" : "File");
                ImGui::tableSetColumnIndex(2);
                ImGui::text(file.path.asPointer());

                // (moved drag start up)
            }
            ImGui::endTable();
        }
    }

    void SearchView::startSearch()
    {
        stopSearch();
        results.removeAll();
        resultPathSet.removeAll();
        cancelRequested = false;
        isSearching = true;
        pushHistory();

        Mosaic::Files::SearchRequest req;
        req.sourcePath = sourcePath;
        req.includeSubfolders = includeSubfolders;
        req.matchMode = (matchMode == SearchMatchMode::All) ? Mosaic::Files::SearchMatchMode::All : Mosaic::Files::SearchMatchMode::Any;
        req.fileSystem = fileSystem.get();
        // Convert criteria
        req.criteria.reserve(criteria.getCount());
        for (auto const& c : criteria)
        {
            Mosaic::Files::SearchCriterion nc;
            nc.field = static_cast<Mosaic::Files::SearchCriterion::Field>(static_cast<int>(c.field));
            nc.type = static_cast<Mosaic::Files::SearchCriterion::ValueType>(static_cast<int>(c.type));
            nc.op = static_cast<Mosaic::Files::SearchCriterion::Operator>(static_cast<int>(c.op));
            nc.value = c.value;
            req.criteria.append(std::move(nc));
        }

        auto onResult = [this](FileEntry const& e)
        {
            std::scoped_lock lock(resultsMutex);
            if (resultPathSet.insert(e.path).second)
            {
                results.append(e);
            }
        };
        auto onDone = [this]()
        {
            isSearching = false;
        };
        auto onError = [](String const&)
        {
        };

        if (fileSearcher)
        {
            fileSearcher->start(req, onResult, onDone, onError);
        }
    }

    void SearchView::stopSearch()
    {
        cancelRequested = true;
        if (fileSearcher)
        {
            fileSearcher->cancel();
        }
        isSearching = false;
    }

    bool SearchView::matches(FileEntry const& e, SearchCriterion const& c) const
    {
        using Field = SearchCriterion::Field;
        using Op = SearchCriterion::Operator;

        String lhs;
        switch (c.field)
        {
            case Field::None:
                lhs.removeAll();
                break;
            case Field::Filename:
                lhs = e.name;
                break;
            case Field::FileType:
                lhs = e.extension;
                break;
            case Field::DocumentType:
                lhs = e.extension; // placeholder; future: map high-level types
                break;
            case Field::FileSize:
                lhs = StringUtilities::toString(e.size);
                break;
            case Field::ModifiedDate:
                lhs = StringUtilities::toString((long long)std::chrono::duration_cast<std::chrono::seconds>(e.modifiedTime.time_since_epoch()).count());
                break;
        }

        String const& rhs = c.value;

        auto parseDate = [](String const& s) -> long long
        {
            // Expect yyyy/mm/dd or yyyy-mm-dd
            int y = 0, m = 0, d = 0;
            char sep1 = 0, sep2 = 0;
            if (sscanf(s.asPointer(), "%d%c%d%c%d", &y, &sep1, &m, &sep2, &d) == 5 && ((sep1 == '/' || sep1 == '-') && (sep2 == '/' || sep2 == '-')))
            {
                return static_cast<long long>(y) * 10000LL + static_cast<long long>(m) * 100LL + static_cast<long long>(d);
            }

            return 0LL;
        };

        auto icaseFind = [](String const& haystack, String const& needle)
        {
            if (needle.isEmpty())
            {
                return true;
            }
            auto h = haystack;
            auto n = needle;
            std::transform(h.begin(), h.end(), h.begin(), [](unsigned char ch)
                           {
                               return (char)std::tolower(ch);
                           });
            std::transform(n.begin(), n.end(), n.begin(), [](unsigned char ch)
                           {
                               return (char)std::tolower(ch);
                           });
            return h.findFirst(n) != String::InvalidIndex;
        };

        switch (c.op)
        {
            case Op::Contains:
                return icaseFind(lhs, rhs);
            case Op::Equals:
                return lhs == rhs;
            case Op::NotEquals:
                return lhs != rhs;
            case Op::StartsWith:
                return lhs.findLast(rhs, 0) == 0;
            case Op::EndsWith:
                return lhs.endsWith(rhs);
            case Op::IsGreaterThan:
                if (c.type == SearchCriterion::ValueType::Date)
                    return parseDate(lhs) > parseDate(rhs);
                return StringUtilities::tryParseInt64(lhs).getValueOr(0) > StringUtilities::tryParseInt64(rhs).getValueOr(0);
            case Op::IsLessThan:
                if (c.type == SearchCriterion::ValueType::Date)
                    return parseDate(lhs) < parseDate(rhs);
                return StringUtilities::tryParseInt64(lhs).getValueOr(0) < StringUtilities::tryParseInt64(rhs).getValueOr(0);
            case Op::IsGreaterOrEqual:
                if (c.type == SearchCriterion::ValueType::Date)
                    return parseDate(lhs) >= parseDate(rhs);
                return StringUtilities::tryParseInt64(lhs).getValueOr(0) >= StringUtilities::tryParseInt64(rhs).getValueOr(0);
            case Op::IsLessOrEqual:
                if (c.type == SearchCriterion::ValueType::Date)
                    return parseDate(lhs) <= parseDate(rhs);
                return StringUtilities::tryParseInt64(lhs).getValueOr(0) <= StringUtilities::tryParseInt64(rhs).getValueOr(0);
        }
        return false;
    }

    bool SearchView::matchesAll(FileEntry const& e) const
    {
        for (auto const& c : criteria)
        {
            if (!matches(e, c))
            {
                return false;
            }
        }
        return true;
    }

    bool SearchView::matchesAny(FileEntry const& e) const
    {
        for (auto const& c : criteria)
        {
            if (matches(e, c))
            {
                return true;
            }
        }
        return criteria.isEmpty();
    }
    bool SearchView::hasValidCriteria() const
    {
        if (criteria.isEmpty())
        {
            return false;
        }
        for (auto const& c : criteria)
        {
            if (!c.value.isEmpty())
            {
                return true;
            }
        }
        return false;
    }

    void SearchView::pushHistory()
    {
        // Only record meaningful entries
        if (!hasValidCriteria())
        {
            return;
        }
        // Deduplicate consecutive identical entries (manual compare)
        if (!history.isEmpty() && history.front().criteria.getCount() == criteria.getCount())
        {
            bool same = true;

            for (size_t i = 0; i < criteria.getCount(); ++i)
            {
                auto const& a = history.front().criteria[i];
                auto const& b = criteria[i];
                if (a.field != b.field || a.op != b.op || a.value != b.value)
                {
                    same = false;
                    break;
                }
            }

            if (same && history.front().sourcePath == sourcePath && history.front().includeSubfolders == includeSubfolders && history.front().matchMode == matchMode)
            {
                return;
            }
        }
        history.insert(history.begin(), SearchState{sourcePath, includeSubfolders, matchMode, criteria});
        if (history.getCount() > maxHistory)
        {
            history.resize(maxHistory);
        }
    }

    void SearchView::searchWorker()
    {
        String root = sourcePath;
        auto filter = [this](FileEntry const& e)
        {
            if (e.isDirectory())
            {
                return false;
            }

            return matchMode == SearchMatchMode::All ? matchesAll(e) : matchesAny(e);
        };

        auto progress = [this](String const& current, size_t /*processed*/)
        {
            if (cancelRequested.load())
            {
                return;
            }

            if (!current.isEmpty())
            {
                try
                {
                    FileEntry e = fileSystem->getEntry(current);

                    if (e.isRegularFile())
                    {
                        bool const ok = matchMode == SearchMatchMode::All ? matchesAll(e) : matchesAny(e);
                        if (ok)
                        {
                            std::scoped_lock lock(resultsMutex);

                            if (resultPathSet.insert(e.path).second)
                            {
                                results.append(std::move(e));
                            }
                        }
                    }
                }
                catch (std::exception const&)
                {
                }
            }
        };

        try
        {
            if (!includeSubfolders)
            {
                auto listResult = fileSystem->list(root);
                for (auto const& e : listResult)
                {
                    if (cancelRequested.load())
                    {
                        break;
                    }

                    if (e.isDirectory())
                    {
                        continue;
                    }

                    if ((matchMode == SearchMatchMode::All ? matchesAll(e) : matchesAny(e)))
                    {
                        std::scoped_lock lock(resultsMutex);
                        if (resultPathSet.insert(e.path).second)
                        {
                            results.append(e);
                        }
                    }
                }
            }
            else
            {
                // Rely on progress callback for progressive accumulation; final vector is ignored to avoid duplicates
                (void)fileSystem->listRecursive(root, filter, progress);
            }
        }
        catch (std::exception const&)
        {
            // Ignore inaccessible roots or traversal errors
        }

        isSearching = false;
    }
}
