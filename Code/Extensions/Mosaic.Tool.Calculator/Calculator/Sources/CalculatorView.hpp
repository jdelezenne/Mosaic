#pragma once

#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/UI/ToolView.hpp"

namespace Mosaic
{
    class CalculatorView final : public UI::ToolView
    {
    private:
        // Calculator state
        String display = "0";
        double currentValue = 0.0;
        double storedValue = 0.0;
        char currentOperation = '\0';
        bool waitingForOperand = false;
        bool hasDecimalPoint = false;
        bool hasError = false;

        // UI settings (loaded from ExtensionSettings)
        float displayHeight = 60.0f;
        float buttonSize = 50.0f;
        float buttonSpacing = 4.0f;

    public:
        CalculatorView();
        ~CalculatorView() override = default;

        bool initialize() override;

    private:
        // Calculator operations
        void inputDigit(int digit);
        void inputDecimalPoint();
        void inputOperation(char op);
        void calculate();
        void clear();
        void clearEntry();

        // Utility functions
        void updateDisplay();
        bool isOperator(char c) const;
        double performOperation(double left, char op, double right) const;
        String formatNumber(double value) const;

        // UI helpers
        void renderDisplay();
        void renderButtons();
        bool renderCalculatorButton(char const* label, bool isEnabled = true);

        // Settings management
        void loadSettings();

    protected:
        void renderContent() override;
    };
}
