#include "CameraModule.hpp"

namespace Mosaic
{
    bool CameraModule::initialize()
    {
        return true;
    }

    void CameraModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::CameraModule, CameraModule)
