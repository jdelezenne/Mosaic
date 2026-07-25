#include "Mosaic/Atlas/Application.hpp"

#include <iostream>

namespace
{
    int runApplication([[maybe_unused]] int argc, [[maybe_unused]] char* argv[])
    {
        Mosaic::Atlas::Application app;

        if (!app.initialize())
        {
            std::cerr << "Failed to initialize the application\n";
            return 1;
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
