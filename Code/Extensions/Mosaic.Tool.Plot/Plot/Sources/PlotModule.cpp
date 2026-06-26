#include "PlotModule.hpp"
#include "PlotView.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/ViewProvider.hpp"

namespace Mosaic
{
    bool PlotModule::initialize()
    {
        MOSAIC_WITH_REQUIRE_SERVICE(ProviderService,
                                    UI::ToolViewInfo plotViewInfo{
                                        .id = "tool.plot",
                                        .title = "Plot",
                                        .icon = "📈",
                                        .description = "Plot expressions with ExprTk",
                                        .createView = []()
        {
            return std::make_unique<PlotView>();
        }};

                                    service->registerProvider<UI::ViewProvider>(this, plotViewInfo););
        return true;
    }

    void PlotModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::PlotModule, PlotModule)


