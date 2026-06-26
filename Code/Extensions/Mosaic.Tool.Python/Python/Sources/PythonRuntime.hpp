#pragma once

#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"

#include <cstdint>
#include <mutex>

namespace Mosaic
{
    /// @brief Basic embedded Python runtime facade for querying commands and types
    class PythonRuntime final
    {
    private:
        bool initialized = false;
        std::mutex initMutex;

    public:
        PythonRuntime() = default;
        ~PythonRuntime() = default;

        bool initialize();
        void finalize();

        Vector<String> listCommands() const;
        bool runCommand(String const& id, Vector<String> const& args) const;

        struct TypeSummary
        {
            String qualifiedName;
            std::uint64_t typeId = 0;
            bool isEnum = false;
            bool isClass = false;
        };

        Vector<TypeSummary> listTypes() const;

        bool executeScriptsIn(String const& directoryPath);

        bool exec(String const& code, String& stdoutText, String& stderrText);
    };
}
