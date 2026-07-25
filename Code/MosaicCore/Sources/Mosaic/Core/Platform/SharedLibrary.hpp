#pragma once

#include "Mosaic/Core/Foundation.hpp"

namespace Mosaic
{
    namespace Platform
    {
        /// Platform-specific handle type
#if defined(MOSAIC_PLATFORM_WINDOWS)
        using SharedLibraryHandle = void*;
#elif defined(MOSAIC_PLATFORM_MACOS)
        using SharedLibraryHandle = void*;
#elif defined(MOSAIC_PLATFORM_LINUX)
        using SharedLibraryHandle = void*;
#endif

        /// Load a shared library from the given path.
        /// @param path The path to the shared library file
        /// @return A handle to the library on success, nullptr on failure
        SharedLibraryHandle loadSharedLibrary(String const& path);

        /// Free a previously loaded shared library.
        /// @param handle The library handle to free (safe to call with nullptr)
        void freeSharedLibrary(SharedLibraryHandle handle);

        /// Get the address of a symbol in a loaded shared library.
        /// @param handle The library handle
        /// @param symbolName The name of the symbol to find
        /// @return Symbol address on success, nullptr if symbol not found or handle invalid
        void* getSharedLibrarySymbol(SharedLibraryHandle handle, String const& symbolName);

        /// Get the platform-specific shared library file extension.
        /// @return ".dll" on Windows, ".dylib" on macOS, ".so" on Linux
        String getSharedLibraryExtension();
    }
}
