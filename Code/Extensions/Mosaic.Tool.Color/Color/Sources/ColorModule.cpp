#include "ColorModule.hpp"
#include "ColorView.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/ViewProvider.hpp"

namespace Mosaic
{
	bool ColorModule::initialize()
	{
		MOSAIC_WITH_REQUIRE_SERVICE(
			ProviderService,
			UI::ToolViewInfo viewInfo{
				.id = "tool.color",
				.title = "Color Picker",
				.icon = "🎨",
				.description = "HSV color picker",
				.createView = []()
		{
			return std::make_unique<ColorView>();
		}};

			service->registerProvider<UI::ViewProvider>(this, viewInfo);
			;);
		return true;
	}

	void ColorModule::finalize()
	{
	}
}

MOSAIC_MODULE(Mosaic::ColorModule, ColorModule)


