#include "Mosaic/Application.hpp"
#include "Mosaic/Core/ConsoleLogTarget.hpp"
#include "Mosaic/Core/Logging.hpp"

#include <filesystem>
#include <iostream>

namespace
{
    int runApplication(int argc, char* argv[])
    {
        Mosaic::Logging::Logger::get().addTarget(
            std::make_shared<Mosaic::Logging::ConsoleLogTarget>());

        Mosaic::Application app;

        if (!app.initialize())
        {
            std::cerr << "Failed to initialize the application\n";
            return 1;
        }

        if (argc > 1)
        {
            MOSAIC_SYSTEM_LOG_ALWAYS_INFO("CommandLine", "Processing {} command line argument(s)", argc - 1);

            // Open all files/directories passed as arguments
            for (int i = 1; i < argc; ++i)
            {
                String const path = argv[i];

                // Skip arguments that start with '-' (potential flags in the future)
                if (path.isEmpty() || path[0] == '-')
                {
                    MOSAIC_SYSTEM_LOG_ALWAYS_INFO("CommandLine", "Skipping argument: '{}'", path);
                    continue;
                }

                // Validate that the path exists before trying to open it
                std::filesystem::path const fsPath(path);

                if (FileUtilities::exists(fsPath) && !ec)
                {
                    MOSAIC_SYSTEM_LOG_ALWAYS_INFO("CommandLine", "Opening path: '{}'", path);
                    app.openPath(path);
                }
                else
                {
                    String errorMsg = ec ? ec.message() : "Path does not exist";
                    MOSAIC_SYSTEM_LOG_ALWAYS_ERROR("CommandLine", "Cannot open path '{}': {}", path, errorMsg);
                    std::cerr << "Error: Cannot open path '" << path << "': " << errorMsg << "\n";
                }
            }
        }

        app.run();

        app.finalize();

        return 0;
    }

    int entryPoint(int argc, char* argv[])
    {
#if defined(NDEBUG)
        try
        {
            return runApplication(argc, argv);
        }
        catch (std::exception const& e)
        {
            std::cerr << "Application error: " << e.what() << "\n";
            return 1;
        }
        catch (...)
        {
            std::cerr << "Unknown error occurred\n";
            return 1;
        }
#else
        return runApplication(argc, argv);
#endif
    }
}

#if defined(MOSAIC_PLATFORM_WINDOWS)

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int)
{
    return entryPoint(__argc, __argv);
}

#else

int main(int argc, char* argv[])
{
    return entryPoint(argc, argv);
}

#endif
