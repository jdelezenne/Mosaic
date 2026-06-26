#include "Mosaic/Network/TcpSocket.hpp"

#include "Mosaic/Core/StringUtilities.hpp"

#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
using socket_len_t = int;
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
using socket_len_t = socklen_t;
#endif

namespace Mosaic::Network
{
    TcpSocket::~TcpSocket()
    {
        close();
    }

    bool TcpSocket::setNonBlocking(bool nb)
    {
#if defined(_WIN32)
        u_long mode = nb ? 1 : 0;
        return ioctlsocket(sock, FIONBIO, &mode) == 0;
#else
        int flags = fcntl(sock, F_GETFL, 0);
        if (flags < 0)
            return false;
        if (nb)
            flags |= O_NONBLOCK;
        else
            flags &= ~O_NONBLOCK;
        return fcntl(sock, F_SETFL, flags) == 0;
#endif
    }

    bool TcpSocket::waitForWritable(int timeoutSeconds)
    {
        fd_set wfds;
        FD_ZERO(&wfds);
        FD_SET(sock, &wfds);
        timeval tv{timeoutSeconds, 0};
        int r = select(sock + 1, nullptr, &wfds, nullptr, &tv);
        return r > 0 && FD_ISSET(sock, &wfds);
    }

    bool TcpSocket::waitForReadable(int timeoutSeconds)
    {
        fd_set rfds;
        FD_ZERO(&rfds);
        FD_SET(sock, &rfds);
        timeval tv{timeoutSeconds, 0};
        int r = select(sock + 1, &rfds, nullptr, nullptr, &tv);
        return r > 0 && FD_ISSET(sock, &rfds);
    }

    bool TcpSocket::connect(String const& host, int port, int timeoutSeconds)
    {
#if defined(_WIN32)
        static bool wsaInit = false;
        if (!wsaInit)
        {
            WSADATA w;
            WSAStartup(MAKEWORD(2, 2), &w);
            wsaInit = true;
        }
#endif

        struct addrinfo hints{};
        hints.ai_family = AF_UNSPEC;
        hints.ai_socktype = SOCK_STREAM;
        hints.ai_protocol = IPPROTO_TCP;

        struct addrinfo* result = nullptr;
        String portStr = StringUtilities::toString(port);
        if (getaddrinfo(host.asPointer(), portStr.asPointer(), &hints, &result) != 0)
        {
            return false;
        }

        bool ok = false;
        for (struct addrinfo* rp = result; rp != nullptr; rp = rp->ai_next)
        {
            sock = ::socket(rp->ai_family, rp->ai_socktype, rp->ai_protocol);
            if (sock < 0)
                continue;

            setNonBlocking(true);
            int r = ::connect(sock, rp->ai_addr, static_cast<socket_len_t>(rp->ai_addrlen));
            if (r == 0 || waitForWritable(timeoutSeconds))
            {
                connected = true;
                ok = true;
                break;
            }

#if defined(_WIN32)
            closesocket(sock);
#else
            ::close(sock);
#endif
            sock = -1;
        }

        freeaddrinfo(result);

        if (ok)
        {
            setNonBlocking(false);
        }
        return ok;
    }

    void TcpSocket::close()
    {
        if (sock >= 0)
        {
#if defined(_WIN32)
            closesocket(sock);
#else
            ::close(sock);
#endif
            sock = -1;
        }
        connected = false;
    }

    int TcpSocket::sendAll(void const* data, size_t size)
    {
        const char* p = static_cast<const char*>(data);
        size_t sent = 0;
        while (sent < size)
        {
#if defined(_WIN32)
            int n = ::send(sock, p + sent, static_cast<int>(size - sent), 0);
#else
            int n = static_cast<int>(::send(sock, p + sent, size - sent, 0));
#endif
            if (n <= 0)
                return -1;
            sent += static_cast<size_t>(n);
        }
        return static_cast<int>(sent);
    }

    int TcpSocket::recvSome(void* buffer, size_t size, int timeoutSeconds)
    {
        if (!waitForReadable(timeoutSeconds))
            return -1;
#if defined(_WIN32)
        int n = ::recv(sock, static_cast<char*>(buffer), static_cast<int>(size), 0);
#else
        int n = static_cast<int>(::recv(sock, buffer, size, 0));
#endif
        return n;
    }
}
