#pragma once

#include "Mosaic/Extensions/Module.hpp"
#include "Mosaic/Core/CallbackManager.hpp"

namespace Mosaic
{
    class FileUIModule final : public Module
    {
    public:
        bool initialize() override;
        void finalize() override;

    private:
        CallbackHandle useSystemIconsChangedHandle = INVALID_CALLBACK_HANDLE;
    };
}
