#include "QoiImageModule.hpp"
#include "QoiImageDecoder.hpp"
#include "QoiImageDetector.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Providers/DataProvider.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

namespace Mosaic::Qoi
{
	bool QoiImageModule::initialize()
	{
		auto& providerService = getService<ProviderService>();

		Data::DecoderInfo decoder{
			.id = "decoder.image.qoi",
			.types = Data::DataType::make(
				MOSAIC_TYPE_ID(Data::Image),
				{
					"qoi",
				}),
			.create = []()
			{
				return std::make_shared<QoiImageDecoder>();
			},
			.detector = qoiImageDetector,
		};

		providerService.registerProvider<DataProvider>(
			this,
			decoder);

		return true;
	}

	void QoiImageModule::finalize()
	{
	}
}

MOSAIC_MODULE(Mosaic::Qoi::QoiImageModule, QoiImageModule)

