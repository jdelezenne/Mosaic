#include "Mosaic/Network/SmtpClient.hpp"

#include "Ark/Strings/Base64.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Network/DnsClient.hpp"
#include "Mosaic/Network/TcpSocket.hpp"
#include "Mosaic/Network/TlsSocket.hpp"

namespace Mosaic::Network
{
    bool SmtpClient::send(
        String const& from,
        String const& to,
        String const& subject,
        String const& body,
        String& outError)
    {
        TcpSocket sock;
        if (!sock.connect(host, port, 10))
        {
            outError = "Failed to connect to SMTP server";
            return false;
        }

        if (!expectCode(sock, 220, outError))
            return false;
        sendLine(sock, "EHLO mosaic.local\r\n");
        String ehlo = readLine(sock); // capture first line
        if (ehlo.getCount() < 3)
            return false;
        int lastCode = StringUtilities::tryParseInt32(ehlo.substring(0, 3)).getValueOr(0);
        if (lastCode != 250)
        {
            outError = std::format("SMTP unexpected code: {} line: {}", lastCode, ehlo);
            return false;
        }
        // consume remaining EHLO lines
        while (ehlo.getCount() > 3 && ehlo[3] == '-')
        {
            ehlo = readLine(sock);
        }

        // Try STARTTLS only if SSL requested; TLS layer is currently stubbed
        if (useSSL)
        {
            maybeStartTls(sock, ehlo, outError);
        }

        // AUTH LOGIN if credentials provided (no TLS yet)
        if (!username.isEmpty())
        {
            sendLine(sock, "AUTH LOGIN\r\n");
            if (!expectCode(sock, 334, outError))
                return false; // Expect username prompt
            {
                Ark::String const userB64 = Ark::Base64::encode(
                    reinterpret_cast<uint8 const*>(username.asPointer()),
                    username.getCount());
                sendLine(sock, String(userB64.asPointer(), userB64.getCount()) + "\r\n");
            }
            if (!expectCode(sock, 334, outError))
                return false; // Expect password prompt
            {
                Ark::String const passB64 = Ark::Base64::encode(
                    reinterpret_cast<uint8 const*>(password.asPointer()),
                    password.getCount());
                sendLine(sock, String(passB64.asPointer(), passB64.getCount()) + "\r\n");
            }
            if (!expectCode(sock, 235, outError))
                return false; // Auth succeeded
        }

        sendLine(sock, "MAIL FROM:<" + from + ">\r\n");
        if (!expectCode(sock, 250, outError))
            return false;
        sendLine(sock, "RCPT TO:<" + to + ">\r\n");
        if (!expectCode(sock, 250, outError))
            return false;
        sendLine(sock, "DATA\r\n");
        if (!expectCode(sock, 354, outError))
            return false;

        String headers;
        headers += "From: " + from + "\r\n";
        headers += "To: " + to + "\r\n";
        headers += "Subject: " + subject + "\r\n";
        headers += "Content-Type: text/plain; charset=utf-8\r\n\r\n";

        sendLine(sock, headers);
        sendLine(sock, body + "\r\n");
        sendLine(sock, ".\r\n");
        if (!expectCode(sock, 250, outError))
            return false;
        sendLine(sock, "QUIT\r\n");
        expectCode(sock, 221, outError); // best effort
        return true;
    }

    bool SmtpClient::sendDirect(String const& from,
                                String const& to,
                                String const& subject,
                                String const& body,
                                String& outError)
    {
        auto lstrip = [](String s)
        {
            s.removeRange(s.begin(), std::find_if(s.begin(), s.end(), [](int ch)
                                                  {
                                                      return !std::isspace(ch);
                                                  }));
            return s;
        };

        auto rstrip = [](String s)
        {
            s.removeRange(std::find_if(s.rbegin(), s.rend(), [](int ch)
                                       {
                                           return !std::isspace(ch);
                                       })
                              .base(),
                          s.end());
            return s;
        };
        String toClean = rstrip(lstrip(to));
        auto at = toClean.firstIndexOf('@');
        if (at.hasValue())
        {
            outError = "Invalid recipient";
            return false;
        }
        String domain = toClean.substring(at.getValue() + 1);
        Vector<MxRecord> mx;
        if (!DnsClient::resolveMx(domain, mx) || mx.isEmpty())
        {
            outError = "No MX records";
            return false;
        }
        for (auto const& rec : mx)
        {
            host = rec.exchange;
            port = 25;
            String err;
            if (send(from, toClean, subject, body, err))
                return true;
            outError = err; // try next MX
        }
        return false;
    }

    bool SmtpClient::expectCode(TcpSocket& sock, int code, String& outError)
    {
        String line;
        int lastCode = 0;
        bool more = false;

        do
        {
            line = readLine(sock);
            if (line.getCount() < 3)
            {
                outError = "No SMTP response (timeout)";
                return false;
            }

            lastCode = StringUtilities::toInt(line.substring(0, 3).asPointer());
            more = line.getCount() > 3 && line[3] == '-';
        }
        while (more);

        if (lastCode != code)
        {
            outError = std::format("SMTP unexpected code: {} line: {}", lastCode, line);
            return false;
        }

        return true;
    }

    bool SmtpClient::sendLine(TcpSocket& sock, String const& line)
    {
        return sock.sendAll(line.asPointer(), line.getCount()) == static_cast<int>(line.getCount());
    }

    String SmtpClient::readLine(TcpSocket& sock)
    {
        String out;
        char c;

        while (true)
        {
            int n = sock.recvSome(&c, 1, 10);
            if (n <= 0)
            {
                break;
            }

            out.append(c);
            if (out.getCount() >= 2 && out[out.getCount() - 2] == '\r' && out[out.getCount() - 1] == '\n')
            {
                break;
            }
        }
        return out;
    }

    bool SmtpClient::maybeStartTls(TcpSocket& sock, String const& /*ehloResponse*/, String& outError)
    {
        if (!useSSL)
            return false;
        // Try STARTTLS unconditionally; if server doesn't support, it returns 502/454
        sendLine(sock, "STARTTLS\r\n");
        String line = readLine(sock);
        if (line.getCount() >= 3 && StringUtilities::tryParseInt32(line.substring(0, 3)).getValueOr(0) == 220)
        {
            TlsSocket tls;
            if (!tls.startTls(sock, host))
            {
                outError = "STARTTLS handshake failed";
                return false;
            }
            // Re-issue EHLO over TLS not implemented in this minimal adapter; fall back to plain commands via TcpSocket wrappers
            return true;
        }
        return false;
    }

}
