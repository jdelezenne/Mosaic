#include "PetsModule.hpp"

namespace Mosaic
{
    bool PetsModule::initialize()
    {
        return true;
    }

    void PetsModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::PetsModule, PetsModule)
