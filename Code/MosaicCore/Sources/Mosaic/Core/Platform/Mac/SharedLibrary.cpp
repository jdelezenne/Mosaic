#include "Mosaic/Core/Platform/SharedLibrary.hpp"
#include "Mosaic/Core/Logging.hpp"

#include <dlfcn.h>

namespace Mosaic
{
    namespace Platform
    {
        SharedLibraryHandle loadSharedLibrary(String const& path)
        {
            void* const handle = dlopen(path.asPointer(), RTLD_LAZY | RTLD_LOCAL);

            if (handle == nullptr)
            {
                char const* const error = dlerror();
                MOSAIC_LOG_ERROR("Platform", "Failed to load library {}: {}", path, (error ? error : "Unknown error"));
                return nullptr;
            }

            return handle;
        }

        void freeSharedLibrary(SharedLibraryHandle handle)
        {
            if (handle != nullptr)
            {
                dlclose(handle);
            }
        }

        void* getSharedLibrarySymbol(SharedLibraryHandle handle, String const& symbolName)
        {
            if (handle == nullptr)
            {
                return nullptr;
            }

            // Clear any existing error
            dlerror();

            void* symbol = dlsym(handle, symbolName.asPointer());

            char const* error = dlerror();
            if (error != nullptr)
            {
                MOSAIC_LOG_ERROR("Platform", "Failed to find symbol {}: {}", symbolName, error);
                return nullptr;
            }

            return symbol;
        }

        String getSharedLibraryExtension()
        {
#if defined(MOSAIC_PLATFORM_MACOS)
            return ".dylib";
#else
            return ".so";
#endif
        }
    }
}
