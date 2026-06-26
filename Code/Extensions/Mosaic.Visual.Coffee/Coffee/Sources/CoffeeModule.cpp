#include "CoffeeModule.hpp"

namespace Mosaic
{
    bool CoffeeModule::initialize()
    {
        return true;
    }

    void CoffeeModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::CoffeeModule, CoffeeModule)


