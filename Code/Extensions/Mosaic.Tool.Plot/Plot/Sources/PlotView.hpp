#pragma once

#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"
#include "Mosaic/UI/ToolView.hpp"

namespace Mosaic
{
    class PlotView final : public UI::ToolView
    {
    private:
        struct PlotEntry final
        {
            String label = "f1";
            String expression = "sin(x)";
            ImVec4 color = ImVec4(0.35f, 0.80f, 1.0f, 1.0f);
            Vector<float> xSamples;
            Vector<float> ySamples;
            bool visible = true;
            bool needsRecompute = true;
            bool compileOk = true;
            String compileError;
            int compileErrorPos = -1;
        };

        Vector<PlotEntry> entries;

        float xMin = -10.0f;
        float xMax = 10.0f;
        int sampleCount = 512;
        bool autoFitY = true;
        float manualYMin = -1.0f;
        float manualYMax = 1.0f;

    public:
        PlotView();
        ~PlotView() override = default;

        bool initialize() override;

    protected:
        void renderContent() override;

    private:
        void renderEditorPanel();
        void renderPlotPanel();
        void ensureSamples();
        void recomputeSamples();
        void validateExpression(PlotEntry& e);
        void addEntry();
        void removeEntry(size_t index);
        static ImVec4 makeColorForIndex(int index);
        static void computeNiceTicks(float min, float max, int maxTicks, float& tickStart, float& tickStep, float& tickEnd);
    };
}
