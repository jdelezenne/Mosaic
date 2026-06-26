#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic
{
	class AssociationsViewModule final : public Module
	{
	public:
		AssociationsViewModule() = default;
		~AssociationsViewModule() override = default;

		bool initialize() override;
		void finalize() override;
	};
}


