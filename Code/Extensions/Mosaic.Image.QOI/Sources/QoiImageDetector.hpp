#pragma once

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Data/DataSource.hpp"
#include "Mosaic/Data/DataType.hpp"

namespace Mosaic::Qoi
{
	inline Optional<Data::DataType> qoiImageDetector(Data::DataSource& source)
	{
		if (source.stream == nullptr || !source.stream->canRead())
		{
			return nilOption;
		}

		uint8 signature[4] = {};
		usize const size = source.stream->read(signature, sizeof(signature));

		if (size < sizeof(signature))
		{
			return nilOption;
		}

		bool match = (signature[0] == 'q' &&
		              signature[1] == 'o' &&
		              signature[2] == 'i' &&
		              signature[3] == 'f');

		if (!match)
		{
			return nilOption;
		}

		return Data::DataType{
			.typeId = getTypeId<Data::Image>(),
			.extension = "qoi",
			.mime = "image/qoi",
		};
	}
}

