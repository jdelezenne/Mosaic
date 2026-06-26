#include "SearchCriteriaUI.hpp"

#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/ImGuiFunctions.hpp"

namespace Mosaic::UI
{
    bool renderSearchCriteria(Mosaic::Files::SearchRequest& request)
    {
        using Field = Mosaic::Files::SearchCriterion::Field;
        using Op = Mosaic::Files::SearchCriterion::Operator;

        bool submitRequested = false;

        if (request.criteria.isEmpty())
        {
            Mosaic::Files::SearchCriterion c;
            c.field = Field::Filename;
            c.type = Mosaic::Files::SearchCriterion::ValueType::String;
            c.op = Op::Contains;
            c.value.removeAll();
            request.criteria.append(std::move(c));
        }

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
            if (ImGui::inputText("##sourcePath", request.sourcePath, ImGui::InputTextFlags::EnterReturnsTrue))
            {
                submitRequested = true;
            }
            ImGui::sameLine();

            if (ImGui::button("..."))
            {
                if (auto* system = MOSAIC_SERVICE(SystemService))
                {
                    String path = system->showSelectDirectoryDialog("Select Folder", request.sourcePath);

                    if (!path.isEmpty())
                    {
                        request.sourcePath = path;
                    }
                }
            }
        }

        if (ImGui::collapsingHeader("Criteria", ImGui::TreeNodeFlags::DefaultOpen | ImGui::TreeNodeFlags::Framed | ImGui::TreeNodeFlags::SpanAvailWidth))
        {
            if (ImGui::beginTable("criteriaTable", 4, ImGui::TableFlags::Resizable | ImGui::TableFlags::SizingStretchProp | ImGui::TableFlags::RowBg))
            {
                ImGui::tableSetupColumn("Field", ImGui::TableColumnFlags::WidthFixed, 200.0f);
                ImGui::tableSetupColumn("Operator", ImGui::TableColumnFlags::WidthFixed, 220.0f);
                ImGui::tableSetupColumn("Value", ImGui::TableColumnFlags::WidthStretch);
                ImGui::tableSetupColumn("Actions", ImGui::TableColumnFlags::WidthFixed, 100.0f);

                for (usize i = 0; i < request.criteria.getCount(); ++i)
                {
                    ImGui::pushID(static_cast<int>(i));
                    auto& c = request.criteria[i];
                    ImGui::tableNextRow();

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
                        auto coerceForType = [&](Mosaic::Files::SearchCriterion::ValueType newType)
                        {
                            c.type = newType;

                            if (newType == Mosaic::Files::SearchCriterion::ValueType::Number)
                            {
                                if (!isNumericOp(c.op) && c.op != Op::Equals && c.op != Op::NotEquals)
                                {
                                    c.op = Op::IsGreaterThan;
                                }
                            }
                            else if (newType == Mosaic::Files::SearchCriterion::ValueType::Date)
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
                            coerceForType(Mosaic::Files::SearchCriterion::ValueType::String);
                        }

                        if (ImGui::selectable("File Type", c.field == Field::FileType))
                        {
                            c.field = Field::FileType;
                            coerceForType(Mosaic::Files::SearchCriterion::ValueType::String);
                        }

                        if (ImGui::selectable("File Size", c.field == Field::FileSize))
                        {
                            c.field = Field::FileSize;
                            coerceForType(Mosaic::Files::SearchCriterion::ValueType::Number);
                        }

                        if (ImGui::selectable("Modified Date", c.field == Field::ModifiedDate))
                        {
                            c.field = Field::ModifiedDate;
                            coerceForType(Mosaic::Files::SearchCriterion::ValueType::Date);
                        }
                        ImGui::endCombo();
                    }

                    ImGui::tableSetColumnIndex(1);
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
                        if (c.type == Mosaic::Files::SearchCriterion::ValueType::String)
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

                    ImGui::tableSetColumnIndex(2);
                    ImGui::setNextItemWidth(-1.0f);

                    if (c.type == Mosaic::Files::SearchCriterion::ValueType::Number)
                    {
                        if (ImGui::inputText("##value_num", c.value, ImGui::InputTextFlags::CharsDecimal | ImGui::InputTextFlags::EnterReturnsTrue))
                        {
                            submitRequested = true;
                        }
                    }
                    else if (c.type == Mosaic::Files::SearchCriterion::ValueType::Date)
                    {
                        if (ImGui::inputTextWithHint("##value_date", "yyyy/mm/dd", c.value, ImGui::InputTextFlags::EnterReturnsTrue))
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

                    ImGui::tableSetColumnIndex(3);

                    if (ImGui::smallButton("$(plus)##ins_"))
                    {
                        Mosaic::Files::SearchCriterion nc;
                        nc.field = Mosaic::Files::SearchCriterion::Field::None;
                        nc.type = Mosaic::Files::SearchCriterion::ValueType::String;
                        nc.op = Op::Contains;
                        nc.value.removeAll();
                        request.criteria.insert(request.criteria.begin() + static_cast<long>(i + 1), std::move(nc));
                    }
                    ImGui::sameLine();
                    bool const canRemove = request.criteria.getCount() > 1;

                    if (!canRemove)
                    {
                        ImGui::beginDisabled(true);
                    }

                    if (ImGui::smallButton("$(trash)##del_"))
                    {
                        if (request.criteria.getCount() > 1)
                        {
                            request.criteria.removeAt(request.criteria.begin() + static_cast<long>(i));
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
                Mosaic::Files::SearchCriterion c;
                c.field = Field::Filename;
                c.type = Mosaic::Files::SearchCriterion::ValueType::String;
                c.op = Op::Contains;
                c.value.removeAll();
                request.criteria.append(std::move(c));
            }

            ImGui::separator();
            ImGui::textDisabled("Match");
            ImGui::sameLine();
            int mode = request.matchMode == Mosaic::Files::SearchMatchMode::Any ? 0 : 1;
            ImGui::setNextItemWidth(220.0f);
            if (ImGui::beginCombo("##match", mode == 0 ? "If any criteria are met" : "If all criteria are met"))
            {
                bool any = (mode == 0);
                if (ImGui::selectable("If any criteria are met", any))
                {
                    request.matchMode = Mosaic::Files::SearchMatchMode::Any;
                }
                bool all = (mode == 1);
                if (ImGui::selectable("If all criteria are met", all))
                {
                    request.matchMode = Mosaic::Files::SearchMatchMode::All;
                }
                ImGui::endCombo();
            }
            ImGui::checkbox("Include All Subfolders", &request.includeSubfolders);
        }

        return submitRequested;
    }
}
