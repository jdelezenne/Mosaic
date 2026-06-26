#pragma once

#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"

namespace Mosaic
{
    /// @brief Simple positional command arguments
    using CommandArguments = Vector<String>;

    /// @brief Transient command context data
    using CommandContext = Vector<String>;
}
