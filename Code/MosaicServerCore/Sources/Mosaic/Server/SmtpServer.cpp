#include "Mosaic/Server/SmtpServer.hpp"
#include "Mosaic/Core/Logging.hpp"

#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
using socket_len_t = int;
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
using socket_len_t = socklen_t;
#endif

namespace Mosaic::Server
{
    SmtpServer::~SmtpServer()
    {
        stop();
    }

    bool SmtpServer::start()
    {
        if (running.load())
            return true;
        running.store(true);
        serverThread = std::thread([this]()
                                   {
                                       runLoop();
                                   });
        MOSAIC_LOG_INFO("SmtpServer", "SMTP server starting on {}:{}", host, port);
        return true;
    }

    void SmtpServer::stop()
    {
        if (!running.load())
            return;
        running.store(false);
        // Proactively close the listening socket to unblock accept()
        if (listenSock >= 0)
        {
#if !defined(_WIN32)
            ::shutdown(listenSock, SHUT_RDWR);
            ::close(listenSock);
#else
            shutdown(listenSock, SD_BOTH);
            closesocket(listenSock);
#endif
            listenSock = -1;
        }

        if (serverThread.joinable())
            serverThread.join();
        MOSAIC_LOG_INFO("SmtpServer", "SMTP server stopped");
    }

    void SmtpServer::runLoop()
    {
#if defined(_WIN32)
        WSADATA w{};
        WSAStartup(MAKEWORD(2, 2), &w);
#endif
        listenSock = ::socket(AF_INET, SOCK_STREAM, 0);
        if (listenSock < 0)
        {
            MOSAIC_LOG_ERROR("SmtpServer", "Failed to create socket");
            running.store(false);
            return;
        }

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(static_cast<uint16_t>(port));
        addr.sin_addr.s_addr = inet_addr(host.isEmpty() ? "127.0.0.1" : host.asPointer());
        int opt = 1;
        setsockopt(listenSock, SOL_SOCKET, SO_REUSEADDR, (char*)&opt, sizeof(opt));
        if (bind(listenSock, (sockaddr*)&addr, sizeof(addr)) < 0)
        {
            MOSAIC_LOG_ERROR("SmtpServer", "Bind failed on {}:{}", host, port);
#if !defined(_WIN32)
            ::close(listenSock);
#else
            closesocket(listenSock);
#endif
            running.store(false);
            return;
        }
        listen(listenSock, 8);

        while (running.load())
        {
            sockaddr_in client{};
            socket_len_t len = sizeof(client);
            int clientSock = accept(listenSock, (sockaddr*)&client, &len);
            if (clientSock < 0)
            {
                if (!running.load())
                    break;
                continue;
            }
            std::thread(&SmtpServer::handleClient, this, clientSock).detach();
        }

        if (listenSock >= 0)
        {
#if !defined(_WIN32)
            ::close(listenSock);
#else
            closesocket(listenSock);
#endif
            listenSock = -1;
        }
    }

    static bool sendLine(int s, char const* line)
    {
#if defined(_WIN32)
        return send(s, line, (int)strlen(line), 0) > 0;
#else
        return ::send(s, line, strlen(line), 0) > 0;
#endif
    }

    void SmtpServer::handleClient(int clientSock)
    {
        sendLine(clientSock, "220 mosaic.local ESMTP\r\n");
        char buf[2048];
        int n;
        String mailFrom, rcptTo, data;
        bool inData = false;
        String acc;
        while ((n = (int)recv(clientSock, buf, sizeof(buf), 0)) > 0)
        {
            acc.append(buf, n);
            // Process complete lines terminated by CRLF
            size_t pos;
            while ((pos = acc.findFirst("\r\n")) != String::InvalidIndex)
            {
                String line = acc.substring(0, pos + 2);  // includes CRLF
                acc.removeRange(0, pos + 2);

                if (inData)
                {
                    if (line == ".\r\n")
                    {
                        inData = false;
                        MOSAIC_LOG_INFO("SmtpServer", "Mail received from='{}' to='{}' size={} bytes", mailFrom, rcptTo, data.getCount());
                        data.removeAll();
                        sendLine(clientSock, "250 OK\r\n");
                    }
                    else
                    {
                        data += line;
                    }
                    continue;
                }

                if (line.findLast("EHLO", 0) == 0 || line.findLast("HELO", 0) == 0)
                {
                    sendLine(clientSock, "250-mosaic.local greets you\r\n");
                    sendLine(clientSock, "250 OK\r\n");
                }
                else if (line.findLast("MAIL FROM:", 0) == 0)
                {
                    mailFrom = line;
                    sendLine(clientSock, "250 OK\r\n");
                }
                else if (line.findLast("RCPT TO:", 0) == 0)
                {
                    rcptTo = line;
                    sendLine(clientSock, "250 OK\r\n");
                }
                else if (line.findLast("DATA", 0) == 0)
                {
                    sendLine(clientSock, "354 End data with <CR><LF>.<CR><LF>\r\n");
                    inData = true;
                }
                else if (line.findLast("QUIT", 0) == 0)
                {
                    sendLine(clientSock, "221 Bye\r\n");
                    acc.removeAll();
                    goto end_connection;
                }
                else
                {
                    sendLine(clientSock, "250 OK\r\n");
                }
            }
        }
    end_connection:
#if !defined(_WIN32)
        ::close(clientSock);
#else
        closesocket(clientSock);
#endif
    }
}
