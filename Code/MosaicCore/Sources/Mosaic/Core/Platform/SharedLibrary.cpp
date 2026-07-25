#include "Mosaic/Core/Platform/SharedLibrary.hpp"

#include "Mosaic/Core/Logging.hpp"

#include "Ark/Strings/StringSlice.hpp"
#include "Ark/System/SharedLibrary.hpp"

namespace Mosaic::Platform
{
    SharedLibraryHandle loadSharedLibrary(String const& path)
    {
        auto const result = Ark::System::loadSharedLibrary(Ark::StringSlice(path.asPointer(), path.getCount()));
        if (!result)
        {
            Ark::String const& error = result.getError();
            MOSAIC_LOG_ERROR(
                "Platform",
                "Failed to load library {}: {}",
                path,
                String(error.asPointer(), error.getCount()));
            return nullptr;
        }

        return result.getValue();
    }

    void freeSharedLibrary(SharedLibraryHandle handle)
    {
        Ark::System::unloadSharedLibrary(handle);
    }

    void* getSharedLibrarySymbol(SharedLibraryHandle handle, String const& symbolName)
    {
        return Ark::System::getSharedLibrarySymbol(
            handle,
            Ark::StringSlice(symbolName.asPointer(), symbolName.getCount()));
    }

    String getSharedLibraryExtension()
    {
        Ark::String const extension = Ark::System::getSharedLibraryExtension();
        return String(".") + String(extension.asPointer(), extension.getCount());
    }
}
