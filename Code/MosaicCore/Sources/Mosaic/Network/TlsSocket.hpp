#pragma once

#include "Mosaic/Core/Foundation.hpp"

namespace Mosaic::Network
{
    class TcpSocket;

    class TlsSocket
    {
    public:
        TlsSocket() = default;
        ~TlsSocket();

        bool startTls(TcpSocket& tcp, String const& serverName);
        int sendAll(void const* data, size_t size);
        int recvSome(void* buffer, size_t size, int timeoutSeconds = 10);
        void close();
    };
}
