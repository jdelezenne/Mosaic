#pragma once

#include "Mosaic/Core/String.hpp"

namespace Mosaic::Network
{
    class TlsSocket;
    class TcpSocket;

    class SmtpClient
    {
    private:
        String host;
        int port = 25;
        bool useSSL = false;
        String username;
        String password;

    public:
        SmtpClient() = default;

        void setServer(String const& h, int p, bool ssl)
        {
            host = h;
            port = p;
            useSSL = ssl;
        }
        void setAuth(String const& user, String const& pass)
        {
            username = user;
            password = pass;
        }

        bool send(String const& from,
                  String const& to,
                  String const& subject,
                  String const& body,
                  String& outError);

        // Direct-to-MX helper; chooses MX for recipient domain and sends via STARTTLS if supported
        bool sendDirect(String const& from,
                        String const& to,
                        String const& subject,
                        String const& body,
                        String& outError);

    private:
        bool expectCode(TcpSocket& sock, int code, String& outError);
        bool sendLine(TcpSocket& sock, String const& line);
        String readLine(TcpSocket& sock);
        bool maybeStartTls(TcpSocket& sock, String const& ehloResponse, String& outError);
        // Base64 helpers moved to Mosaic::Base64
    };
}
