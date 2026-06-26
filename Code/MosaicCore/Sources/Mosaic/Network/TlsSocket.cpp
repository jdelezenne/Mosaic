#include "Mosaic/Network/TlsSocket.hpp"
#include "Mosaic/Network/TcpSocket.hpp"

namespace Mosaic::Network
{
    TlsSocket::~TlsSocket()
    {
        close();
    }

    bool TlsSocket::startTls(TcpSocket& /*tcp*/, String const& /*serverName*/)
    {
        return false;
    }

    int TlsSocket::sendAll(void const* /*data*/, size_t /*size*/)
    {
        return -1;
    }

    int TlsSocket::recvSome(void* /*buffer*/, size_t /*size*/, int /*timeoutSeconds*/)
    {
        return -1;
    }

    void TlsSocket::close()
    {
    }
}
