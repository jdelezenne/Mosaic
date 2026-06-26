#include "AmbientVisualsModule.hpp"

namespace Mosaic
{
    bool AmbientVisualModule::initialize()
    {
        return true;
    }

    void AmbientVisualModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::AmbientVisualModule, AmbientVisualModule)
