#include "CalculatorView.hpp"

#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/UI/ImGui.hpp"

#include <cmath>
#include <iomanip>
#include <sstream>

namespace Mosaic
{
    CalculatorView::CalculatorView()
        : ToolView(UI::ViewLayoutFlags::None)
    {
    }

    bool CalculatorView::initialize()
    {
        loadSettings();
        return true;
    }

    void CalculatorView::renderContent()
    {
        loadSettings();

        ImVec2 const windowSize(280, 380);
        ImGui::setWindowSize(windowSize, ImGui::Cond::FirstUseEver);

        renderDisplay();
        ImGui::spacing();
        renderButtons();
    }

    void CalculatorView::renderDisplay()
    {
        // Display area with background
        ImGui::pushStyleColor(ImGui::Color::ChildBg, ImVec4(0.1f, 0.1f, 0.1f, 1.0f));
        ImGui::pushStyleVar(ImGui::StyleVar::ChildRounding, 5.0f);

        if (ImGui::beginChild("Display", ImVec2(-1, displayHeight), ImGui::ChildFlags::None))
        {
            // Right-aligned display text
            ImVec2 const contentRegion = ImGui::getContentSize();
            String displayText = hasError ? "Error" : display;

            ImVec2 const textSize = ImGui::measureText(displayText);

            ImGui::SetCursorPosX(contentRegion.x - textSize.x - 10);
            ImGui::SetCursorPosY((displayHeight - textSize.y) * 0.5f - 10);

            if (hasError)
            {
                ImGui::textColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), displayText);
            }
            else
            {
                ImGui::text(displayText);
            }
        }
        ImGui::endChild();

        ImGui::popStyleVar();
        ImGui::popStyleColor();
    }

    void CalculatorView::renderButtons()
    {
        // button layout: 4x6 grid
        // Row 1: C, CE, ←, ÷
        // Row 2: 7, 8, 9, ×
        // Row 3: 4, 5, 6, -
        // Row 4: 1, 2, 3, +
        // Row 5: 0, ., =, (space)

        // Row 1
        if (renderCalculatorButton("C"))
        {
            clear();
        }
        ImGui::sameLine(0.0f, buttonSpacing);

        if (renderCalculatorButton("CE"))
        {
            clearEntry();
        }
        ImGui::sameLine(0.0f, buttonSpacing);

        if (renderCalculatorButton("⌫"))
        {
            if (!display.isEmpty() && display != "0")
            {
                (void)display.removeLast();
                if (display.isEmpty())
                {
                    display = "0";
                }
                if (display.findFirstOf('.') == String::InvalidIndex)
                {
                    hasDecimalPoint = false;
                }
            }
        }
        ImGui::sameLine(0.0f, buttonSpacing);

        if (renderCalculatorButton("÷"))
        {
            inputOperation('/');
        }

        // Row 2
        if (renderCalculatorButton("7"))
        {
            inputDigit(7);
        }
        ImGui::sameLine(0.0f, buttonSpacing);

        if (renderCalculatorButton("8"))
        {
            inputDigit(8);
        }
        ImGui::sameLine(0.0f, buttonSpacing);

        if (renderCalculatorButton("9"))
        {
            inputDigit(9);
        }
        ImGui::sameLine(0.0f, buttonSpacing);

        if (renderCalculatorButton("×"))
        {
            inputOperation('*');
        }

        // Row 3
        if (renderCalculatorButton("4"))
        {
            inputDigit(4);
        }
        ImGui::sameLine(0.0f, buttonSpacing);

        if (renderCalculatorButton("5"))
        {
            inputDigit(5);
        }
        ImGui::sameLine(0.0f, buttonSpacing);

        if (renderCalculatorButton("6"))
        {
            inputDigit(6);
        }
        ImGui::sameLine(0.0f, buttonSpacing);

        if (renderCalculatorButton("-"))
        {
            inputOperation('-');
        }

        // Row 4
        if (renderCalculatorButton("1"))
        {
            inputDigit(1);
        }
        ImGui::sameLine(0.0f, buttonSpacing);

        if (renderCalculatorButton("2"))
        {
            inputDigit(2);
        }
        ImGui::sameLine(0.0f, buttonSpacing);

        if (renderCalculatorButton("3"))
        {
            inputDigit(3);
        }
        ImGui::sameLine(0.0f, buttonSpacing);

        if (renderCalculatorButton("+"))
        {
            inputOperation('+');
        }

        // Row 5
        if (renderCalculatorButton("0"))
        {
            inputDigit(0);
        }
        ImGui::sameLine(0.0f, buttonSpacing);

        if (renderCalculatorButton("."))
        {
            inputDecimalPoint();
        }
        ImGui::sameLine(0.0f, buttonSpacing);

        // Highlight equals button
        ImGui::pushStyleColor(ImGui::Color::Button, ImVec4(0.2f, 0.6f, 0.2f, 1.0f));
        ImGui::pushStyleColor(ImGui::Color::ButtonHovered, ImVec4(0.3f, 0.7f, 0.3f, 1.0f));
        if (renderCalculatorButton("="))
        {
            calculate();
        }
        ImGui::popStyleColor(2);
    }

    bool CalculatorView::renderCalculatorButton(char const* label, bool isEnabled)
    {
        if (!isEnabled)
        {
            ImGui::pushStyleVar(ImGui::StyleVar::Alpha, 0.5f);
        }

        bool clicked = ImGui::button(label, ImVec2(buttonSize, buttonSize));

        if (!isEnabled)
        {
            ImGui::popStyleVar();
            clicked = false;
        }

        return clicked;
    }

    void CalculatorView::inputDigit(int digit)
    {
        if (hasError)
        {
            clear();
        }

        if (waitingForOperand)
        {
            display = StringUtilities::toString(digit);
            waitingForOperand = false;
            hasDecimalPoint = false;
        }
        else
        {
            if (display == "0")
            {
                display = StringUtilities::toString(digit);
            }
            else if (display.getCount() < 15) // Prevent overflow
            {
                display += StringUtilities::toString(digit);
            }
        }

        updateDisplay();
    }

    void CalculatorView::inputDecimalPoint()
    {
        if (hasError)
        {
            clear();
        }

        if (waitingForOperand)
        {
            display = "0.";
            waitingForOperand = false;
            hasDecimalPoint = true;
        }
        else if (!hasDecimalPoint)
        {
            display += ".";
            hasDecimalPoint = true;
        }

        updateDisplay();
    }

    void CalculatorView::inputOperation(char op)
    {
        if (hasError)
        {
            return;
        }

        double const inputValue = StringUtilities::tryParseDouble(display).getValueOr(0.0);

        if (currentOperation != '\0' && !waitingForOperand)
        {
            // Chain operations
            double const result = performOperation(storedValue, currentOperation, inputValue);
            if (std::isfinite(result))
            {
                currentValue = result;
                storedValue = result;
                display = formatNumber(result);
            }
            else
            {
                hasError = true;
                return;
            }
        }
        else
        {
            currentValue = inputValue;
            storedValue = inputValue;
        }

        currentOperation = op;
        waitingForOperand = true;
        updateDisplay();
    }

    void CalculatorView::calculate()
    {
        if (hasError || currentOperation == '\0')
        {
            return;
        }

        double const inputValue = StringUtilities::tryParseDouble(display).getValueOr(0.0);
        double const result = performOperation(storedValue, currentOperation, inputValue);

        if (std::isfinite(result))
        {
            currentValue = result;
            storedValue = result;
            display = formatNumber(result);
            currentOperation = '\0';
            waitingForOperand = true;
            hasDecimalPoint = display.findFirstOf('.') != String::InvalidIndex;
        }
        else
        {
            hasError = true;
        }

        updateDisplay();
    }

    void CalculatorView::clear()
    {
        display = "0";
        currentValue = 0.0;
        storedValue = 0.0;
        currentOperation = '\0';
        waitingForOperand = false;
        hasDecimalPoint = false;
        hasError = false;
    }

    void CalculatorView::clearEntry()
    {
        display = "0";
        hasDecimalPoint = false;
        hasError = false;
    }

    void CalculatorView::updateDisplay()
    {
        // Ensure display is properly formatted
        if (display.isEmpty())
        {
            display = "0";
        }
    }

    bool CalculatorView::isOperator(char c) const
    {
        return c == '+' || c == '-' || c == '*' || c == '/';
    }

    double CalculatorView::performOperation(double left, char op, double right) const
    {
        switch (op)
        {
            case '+':
                return left + right;
            case '-':
                return left - right;
            case '*':
                return left * right;
            case '/':
                if (right == 0.0)
                {
                    return std::numeric_limits<double>::infinity();
                }
                return left / right;
            default:
                return right;
        }
    }

    String CalculatorView::formatNumber(double value) const
    {
        // Handle special cases
        if (!std::isfinite(value))
        {
            return "Error";
        }

        // Check if the value is effectively an integer
        if (std::abs(value - std::round(value)) < 1e-9 && std::abs(value) < 1e15)
        {
            return StringUtilities::toString(static_cast<long long>(std::round(value)));
        }

        // Format as decimal
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(10) << value;
        String result = oss.str();

        // Remove trailing zeros
        if (result.findFirstOf('.') != String::InvalidIndex)
        {
            auto const lastNonZero = result.findLastNotOf('0');
            if (lastNonZero != String::InvalidIndex)
            {
                result.removeRange(lastNonZero + 1);
            }

            if (result.endsWith('.'))
            {
                (void)result.removeLast();
            }
        }

        return result;
    }

    void CalculatorView::loadSettings()
    {
        displayHeight = ExtensionSettings::get<float>("displayHeight");
        buttonSize = ExtensionSettings::get<float>("buttonSize");
        buttonSpacing = ExtensionSettings::get<float>("buttonSpacing");
    }
}
