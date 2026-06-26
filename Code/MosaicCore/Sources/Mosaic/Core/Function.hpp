#pragma once

#include "Mosaic/Core/Types.hpp"

#include <functional>

namespace Mosaic
{
    template <typename Signature>
    using Function = std::function<Signature>;
}
