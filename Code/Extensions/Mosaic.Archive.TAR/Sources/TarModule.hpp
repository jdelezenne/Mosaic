#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic
{
	class TarModule final : public Module
	{
	public:
		bool initialize() override;
		void finalize() override;
	};
}


