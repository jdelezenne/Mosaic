#include "CalculatorModule.hpp"
#include "CalculatorView.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/ViewProvider.hpp"

namespace Mosaic
{
    bool CalculatorModule::initialize()
    {
        MOSAIC_WITH_REQUIRE_SERVICE(ProviderService,
                                    UI::ToolViewInfo calculatorViewInfo{
                                        .id = "tool.calculator",
                                        .title = "Calculator",
                                        .icon = "🔢",
                                        .description = "Basic arithmetic calculator",
                                        .createView = []()
        {
            return std::make_unique<CalculatorView>();
        }};

                                    service->registerProvider<UI::ViewProvider>(this, calculatorViewInfo););
        return true;
    }

    void CalculatorModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::CalculatorModule, CalculatorModule)
