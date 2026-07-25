#pragma once

#include "Mosaic/Core/Foundation.hpp"

#include <chrono>
#include <iostream>

#if defined(_WIN32)
#include <io.h>
#define isatty _isatty
#define fileno _fileno
#else
#include <unistd.h>
#endif

namespace Mosaic::Console
{
    class ConsoleSpinner final
    {
    private:
        static constexpr char const* spinnerFrames[] = {
            "⠋",
            "⠙",
            "⠹",
            "⠸",
            "⠼",
            "⠴",
            "⠦",
            "⠧",
            "⠇",
            "⠏",
        };
        static constexpr int frameCount = 10;

        String message;
        int currentFrame = 0;
        std::chrono::steady_clock::time_point lastUpdate;
        std::chrono::milliseconds frameDelay{80};
        bool running = false;
        bool useAnsiCodes = true;

    public:
        explicit ConsoleSpinner(String const& message)
            : message(message)
            , lastUpdate(std::chrono::steady_clock::now())
        {
            detectAnsiSupport();
        }

        void start()
        {
            running = true;
            currentFrame = 0;
            lastUpdate = std::chrono::steady_clock::now();
            render();
        }

        void update()
        {
            if (!running)
            {
                return;
            }

            auto now = std::chrono::steady_clock::now();
            auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - lastUpdate);

            if (elapsed >= frameDelay)
            {
                currentFrame = (currentFrame + 1) % frameCount;
                lastUpdate = now;
                render();
            }
        }

        void stop(String const& finalMessage = "")
        {
            if (!running)
            {
                return;
            }

            running = false;

            if (useAnsiCodes)
            {
                std::cout << "\r\033[K";
            }

            if (!finalMessage.isEmpty())
            {
                std::cout << finalMessage << std::endl;
            }
            else
            {
                std::cout << std::endl;
            }

            std::cout.flush();
        }

        void setMessage(String const& newMessage)
        {
            message = newMessage;
            if (running)
            {
                render();
            }
        }

        bool isRunning() const
        {
            return running;
        }

    private:
        void detectAnsiSupport()
        {
#if defined(_WIN32)
            useAnsiCodes = true;
#else
            useAnsiCodes = isatty(fileno(stdout)) != 0;
#endif
        }

        void render()
        {
            if (!useAnsiCodes)
            {
                return;
            }

            std::cout << "\r" << spinnerFrames[currentFrame] << " " << message;
            std::cout.flush();
        }
    };
}
