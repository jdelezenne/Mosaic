#include "PlotView.hpp"

#include "Mosaic/UI/ImGui.hpp"

#include <cmath>
#include <limits>

// ExprTk
#include <exprtk.hpp>

namespace Mosaic
{
    PlotView::PlotView()
        : ToolView(UI::ViewLayoutFlags::None)
    {
        addEntry();

        registerLocalPanel(UI::LocalPanelDefinition{
            .id = "editor",
            .title = "Expression",
            .icon = "📝",
            .preferredDock = UI::DockPosition::Left,
            .togglable = true,
            .visibleByDefault = true,
            .renderer = [this]()
            {
                renderEditorPanel();
            },
        });

        registerLocalPanel(UI::LocalPanelDefinition{
            .id = "plot",
            .title = "Plot",
            .icon = "📈",
            .preferredDock = UI::DockPosition::Center,
            .togglable = false,
            .visibleByDefault = true,
            .renderer = [this]()
            {
                renderPlotPanel();
            },
        });
    }

    bool PlotView::initialize()
    {
        return true;
    }

    void PlotView::renderContent()
    {
        renderLocalViewsButton();
        renderLocalDockspaceAndPanels();
    }

    void PlotView::renderEditorPanel()
    {
        // Entries list UI
        bool changed = false;
        int toDelete = -1;
        for (size_t i = 0; i < entries.getCount(); ++i)
        {
            PlotEntry& e = entries[i];
            ImGui::pushID(static_cast<int>(i));
            ImGui::checkbox("##vis", &e.visible);
            ImGui::sameLine();
            ImGui::colorEdit4("##color", &e.color.x, ImGui::ColorEditFlags::NoInputs | ImGui::ColorEditFlags::NoLabel | ImGui::ColorEditFlags::AlphaPreviewHalf);
            ImGui::sameLine();
            ImGui::setNextItemWidth(80.0f);
            ImGui::inputText("##label", e.label);
            ImGui::sameLine();
            ImGui::setNextItemWidth(-50.0f);
            bool changedExpr = ImGui::inputText("##expr", e.expression);
            if (changedExpr)
            {
                validateExpression(e);
                e.needsRecompute = true;
                changed = true;
            }
            ImGui::sameLine();
            if (ImGui::button("✖"))
            {
                toDelete = static_cast<int>(i);
            }

            if (!e.compileOk)
            {
                ImGui::pushStyleColor(ImGui::Color::Text, ImVec4(1.0f, 0.45f, 0.45f, 1.0f));
                String msg = e.compileError;
                if (e.compileErrorPos >= 0)
                {
                    msg += " (pos ";
                    msg += StringUtilities::toString(e.compileErrorPos);
                    msg += ")";
                }
                ImGui::textWrapped(msg);
                ImGui::popStyleColor();

                if (e.compileErrorPos >= 0)
                {
                    ImVec2 const start = ImGui::GetItemRectMin();
                    String prefix = e.expression.substring(0, static_cast<size_t>(e.compileErrorPos));
                    float const prefixW = ImGui::measureText(prefix).x;
                    float const caretX = start.x + prefixW + 2.0f;
                    ImDrawList* dl = ImGui::GetWindowDrawList();
                    float const y0 = start.y + ImGui::GetFrameHeight();
                    float const y1 = y0 + 6.0f;
                    dl->AddLine(ImVec2(caretX, y0), ImVec2(caretX, y1), IM_COL32(255, 100, 100, 255), 2.0f);
                }
            }
            ImGui::popID();
        }

        if (toDelete >= 0 && static_cast<size_t>(toDelete) < entries.getCount())
        {
            removeEntry(static_cast<size_t>(toDelete));
        }

        if (ImGui::button("+ Add"))
        {
            addEntry();
        }

        ImGui::text("X Range");
        ImGui::setNextItemWidth(120.0f);
        changed |= ImGui::DragFloat("Min", &xMin, 0.1f, -100000.0f, xMax - 0.1f, "%.3f");
        ImGui::sameLine();
        ImGui::setNextItemWidth(120.0f);
        changed |= ImGui::DragFloat("Max", &xMax, 0.1f, xMin + 0.1f, 100000.0f, "%.3f");

        ImGui::setNextItemWidth(120.0f);
        changed |= ImGui::DragInt("Samples", &sampleCount, 1.0f, 16, 16384);

        ImGui::separator();
        ImGui::checkbox("Auto-fit Y", &autoFitY);
        if (!autoFitY)
        {
            ImGui::setNextItemWidth(120.0f);
            ImGui::DragFloat("Y Min", &manualYMin, 0.1f, -1000000.0f, manualYMax - 0.1f, "%.3f");
            ImGui::sameLine();
            ImGui::setNextItemWidth(120.0f);
            ImGui::DragFloat("Y Max", &manualYMax, 0.1f, manualYMin + 0.1f, 1000000.0f, "%.3f");
        }

        if (changed)
        {
            for (auto& e : entries)
                e.needsRecompute = true;
        }

        if (ImGui::button("Recompute"))
        {
            for (auto& e : entries)
                e.needsRecompute = true;
        }
    }

    void PlotView::renderPlotPanel()
    {
        ensureSamples();

        ImVec2 const avail = ImGui::getContentSize();
        ImDrawList* drawList = ImGui::GetWindowDrawList();
        ImVec2 const origin = ImGui::GetCursorScreenPos();
        ImVec2 const max = ImVec2(origin.x + avail.x, origin.y + avail.y);

        drawList->AddRectFilled(origin, max, IM_COL32(20, 20, 20, 255), 4.0f);
        drawList->AddRect(origin, max, IM_COL32(60, 60, 60, 255), 4.0f);

        float width = std::max(1.0f, avail.x - 16.0f);
        float height = std::max(1.0f, avail.y - 16.0f);
        ImVec2 const plotMin = ImVec2(origin.x + 8.0f, origin.y + 8.0f);
        ImVec2 const plotMax = ImVec2(plotMin.x + width, plotMin.y + height);

        drawList->AddRect(plotMin, plotMax, IM_COL32(80, 80, 80, 255), 2.0f);

        // Compute Y range across visible, valid entries
        float minY = std::numeric_limits<float>::infinity();
        float maxY = -std::numeric_limits<float>::infinity();
        for (auto const& e : entries)
        {
            if (!e.visible)
                continue;

            for (float v : e.ySamples)
            {
                if (std::isfinite(v))
                {
                    minY = std::min(minY, v);
                    maxY = std::max(maxY, v);
                }
            }
        }

        if (!autoFitY)
        {
            minY = manualYMin;
            maxY = manualYMax;
        }

        if (!(minY < maxY))
        {
            minY = -1.0f;
            maxY = 1.0f;
        }

        // Grid and axes with nice ticks
        float tStart, tStep, tEnd;
        computeNiceTicks(xMin, xMax, 10, tStart, tStep, tEnd);
        for (float t = tStart; t <= tEnd + 1e-6f; t += tStep)
        {
            float const tt = (t - xMin) / (xMax - xMin);
            float const x = plotMin.x + tt * width;
            drawList->AddLine(ImVec2(x, plotMin.y), ImVec2(x, plotMax.y), IM_COL32(60, 60, 60, 255), 1.0f);
            String label = StringUtilities::toString(static_cast<int>(t));
            ImVec2 sz = ImGui::measureText(label);
            ImGui::getWindowDrawContext().addText(ImVec2(x - sz.x * 0.5f, plotMax.y + 2.0f), IM_COL32(180, 180, 180, 255), label);
        }

        computeNiceTicks(minY, maxY, 8, tStart, tStep, tEnd);
        for (float t = tStart; t <= tEnd + 1e-6f; t += tStep)
        {
            float const ty = (t - minY) / (maxY - minY);
            float const y = plotMax.y - ty * height;
            drawList->AddLine(ImVec2(plotMin.x, y), ImVec2(plotMax.x, y), IM_COL32(60, 60, 60, 255), 1.0f);
            String label = StringUtilities::toString(static_cast<int>(t));
            ImGui::getWindowDrawContext().addText(ImVec2(plotMin.x - ImGui::measureText(label).x - 4.0f, y - ImGui::GetTextLineHeight() * 0.5f), IM_COL32(180, 180, 180, 255), label);
        }

        // Draw each entry
        for (size_t ei = 0; ei < entries.getCount(); ++ei)
        {
            PlotEntry const& e = entries[ei];
            if (!e.visible)
                continue;
            if (e.xSamples.getCount() < 2 || e.ySamples.getCount() != e.xSamples.getCount())
                continue;

            ImU32 const color = ImGui::getColorU32(e.color);

            for (size_t i = 1; i < e.xSamples.getCount(); ++i)
            {
                float const yPrev = e.ySamples[i - 1];
                float const yCurr = e.ySamples[i];
                if (!std::isfinite(yPrev) || !std::isfinite(yCurr))
                {
                    continue;
                }
                float const t0 = (e.xSamples[i - 1] - xMin) / (xMax - xMin);
                float const t1 = (e.xSamples[i] - xMin) / (xMax - xMin);
                float const y0 = (yPrev - minY) / (maxY - minY);
                float const y1 = (yCurr - minY) / (maxY - minY);
                ImVec2 const p0 = ImVec2(plotMin.x + t0 * width, plotMax.y - y0 * height);
                ImVec2 const p1 = ImVec2(plotMin.x + t1 * width, plotMax.y - y1 * height);
                drawList->AddLine(p0, p1, color, 2.0f);
            }
        }
    }

    void PlotView::ensureSamples()
    {
        bool anyNeeds = false;
        for (auto& e : entries)
        {
            if (e.needsRecompute)
            {
                anyNeeds = true;
                break;
            }
        }

        if (anyNeeds)
        {
            recomputeSamples();

            for (auto& e : entries)
                e.needsRecompute = false;
        }
    }

    void PlotView::recomputeSamples()
    {
        int const n = std::max(2, sampleCount);
        double const dx = static_cast<double>(xMax - xMin) / static_cast<double>(n - 1);
        for (auto& e : entries)
        {
            validateExpression(e);
            e.xSamples.resize(static_cast<size_t>(n));
            e.ySamples.resize(static_cast<size_t>(n));

            double x = 0.0;
            exprtk::symbol_table<double> symbols;
            symbols.add_variable("x", x);
            symbols.add_constants();

            exprtk::expression<double> expr;
            expr.register_symbol_table(symbols);

            exprtk::parser<double> parser;
            bool const ok = e.compileOk && parser.compile(std::string(e.expression), expr);

            for (int i = 0; i < n; ++i)
            {
                double const xv = static_cast<double>(xMin) + static_cast<double>(i) * dx;
                x = xv;
                double y = std::numeric_limits<double>::quiet_NaN();
                if (ok)
                {
                    y = expr.value();

                    if (!std::isfinite(y))
                    {
                        y = std::numeric_limits<double>::quiet_NaN();
                    }
                }
                e.xSamples[static_cast<size_t>(i)] = static_cast<float>(xv);
                e.ySamples[static_cast<size_t>(i)] = static_cast<float>(y);
            }
        }
    }
}

void Mosaic::PlotView::validateExpression(PlotEntry& e)
{
    e.compileOk = true;
    e.compileError.removeAll();
    e.compileErrorPos = -1;

    exprtk::symbol_table<double> symbols;
    double x = 0.0;
    symbols.add_variable("x", x);
    symbols.add_constants();

    exprtk::expression<double> expr;
    expr.register_symbol_table(symbols);

    exprtk::parser<double> parser;
    if (!parser.compile(std::string(e.expression), expr))
    {
        e.compileOk = false;
        if (parser.error_count() > 0)
        {
            auto const err = parser.get_error(0);
            e.compileError = err.diagnostic;
            e.compileErrorPos = static_cast<int>(err.token.position);
        }
        else
        {
            e.compileError = "Invalid expression";
        }
    }
}

void Mosaic::PlotView::addEntry()
{
    PlotEntry e;
    e.color = makeColorForIndex(static_cast<int>(entries.getCount()));
    entries.appendMake(std::move(e));
}

void Mosaic::PlotView::removeEntry(size_t index)
{
    if (index < entries.getCount())
    {
        entries.removeAt(entries.begin() + static_cast<ptrdiff_t>(index));
    }
}

ImVec4 Mosaic::PlotView::makeColorForIndex(int index)
{
    static ImVec4 palette[] = {
        ImVec4(0.35f, 0.80f, 1.0f, 1.0f),
        ImVec4(0.80f, 0.35f, 1.0f, 1.0f),
        ImVec4(1.00f, 0.60f, 0.20f, 1.0f),
        ImVec4(0.40f, 1.00f, 0.40f, 1.0f),
        ImVec4(1.00f, 0.40f, 0.60f, 1.0f),
        ImVec4(0.90f, 0.90f, 0.30f, 1.0f),
    };
    return palette[index % (sizeof(palette) / sizeof(palette[0]))];
}

void Mosaic::PlotView::computeNiceTicks(float min, float max, int maxTicks, float& tickStart, float& tickStep, float& tickEnd)
{
    float const range = std::max(1e-6f, max - min);
    float const roughStep = range / std::max(1, maxTicks);
    float magnitude = std::pow(10.0f, std::floor(std::log10(roughStep)));
    float residual = roughStep / magnitude;
    float nice = 1.0f;
    if (residual > 5.0f)
        nice = 10.0f;
    else if (residual > 2.0f)
        nice = 5.0f;
    else if (residual > 1.0f)
        nice = 2.0f;
    tickStep = nice * magnitude;
    tickStart = std::floor(min / tickStep) * tickStep;
    tickEnd = std::ceil(max / tickStep) * tickStep;
}
