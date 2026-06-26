#include "Mosaic/Core/Platform/SharedLibrary.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Core/Platform/Windows/Platform.hpp"

namespace Mosaic
{
    namespace Platform
    {
        SharedLibraryHandle loadSharedLibrary(String const& path)
        {
            std::wstring const wPath(path.begin(), path.end());
            HMODULE const handle = LoadLibraryW(wPath);

            if (handle == nullptr)
            {
                DWORD const error = GetLastError();
                MOSAIC_LOG_ERROR("Platform", "Failed to load library {}: {}", path, error);
                return nullptr;
            }

            return static_cast<SharedLibraryHandle>(handle);
        }

        void freeSharedLibrary(SharedLibraryHandle handle)
        {
            if (handle != nullptr)
            {
                HMODULE const hmodule = static_cast<HMODULE>(handle);
                FreeLibrary(hmodule);
            }
        }

        void* getSharedLibrarySymbol(SharedLibraryHandle handle, String const& symbolName)
        {
            if (handle == nullptr)
            {
                return nullptr;
            }

            HMODULE const hmodule = static_cast<HMODULE>(handle);
            return GetProcAddress(hmodule, symbolName);
        }

        String getSharedLibraryExtension()
        {
            return ".dll";
        }
    }
}
