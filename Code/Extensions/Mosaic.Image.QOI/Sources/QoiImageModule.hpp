#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic::Qoi
{
	class QoiImageModule final : public Module
	{
	public:
		QoiImageModule() = default;

		bool initialize() override;
		void finalize() override;
	};
}

