#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic
{
	class SystemInfoModule final : public Module
	{
	public:
		SystemInfoModule() = default;
		~SystemInfoModule() override = default;

		bool initialize() override;
		void finalize() override;
	};
}


