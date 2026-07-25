#pragma once

#include "Mosaic/Core/Common.hpp"
#include "Mosaic/Core/Foundation.hpp"

namespace Mosaic::Network
{
    class TcpSocket
    {
    private:
        int sock = -1;
        bool connected = false;

    public:
        TcpSocket() = default;
        ~TcpSocket();

        MOSAIC_NON_COPYABLE_NON_MOVABLE(TcpSocket)

        bool connect(String const& host, int port, int timeoutSeconds = 10);
        void close();
        bool isConnected() const
        {
            return connected;
        }
        int getNativeHandle() const
        {
            return sock;
        }

        // Send entire buffer; returns bytes sent or -1 on error
        int sendAll(void const* data, size_t size);
        // Receive some data; returns bytes received or -1 on error; 0 on orderly shutdown
        int recvSome(void* buffer, size_t size, int timeoutSeconds = 10);

    private:
        bool setNonBlocking(bool nb);
        bool waitForWritable(int timeoutSeconds);
        bool waitForReadable(int timeoutSeconds);
    };
}
