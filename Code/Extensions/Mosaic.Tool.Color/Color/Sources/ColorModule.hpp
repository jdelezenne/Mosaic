#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic
{
	class ColorModule final : public Module
	{
	public:
		ColorModule() = default;
		~ColorModule() override = default;

		bool initialize() override;
		void finalize() override;
	};
}


