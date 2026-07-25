#pragma once

#include "Mosaic/Core/Common.hpp"
#include "Mosaic/Core/Foundation.hpp"

#include <atomic>
#include <thread>

namespace Mosaic::Server
{
    class SmtpServer
    {
    private:
        String host;
        int port = 1025;
        std::atomic<bool> running{false};
        std::thread serverThread;
        int listenSock = -1;

    public:
        SmtpServer() = default;
        ~SmtpServer();

        MOSAIC_NON_COPYABLE_NON_MOVABLE(SmtpServer)

        void setEndpoint(String const& h, int p)
        {
            host = h;
            port = p;
        }

        bool start();
        void stop();
        bool isRunning() const
        {
            return running.load();
        }

    private:
        void runLoop();
        void handleClient(int clientSock);
    };
}
