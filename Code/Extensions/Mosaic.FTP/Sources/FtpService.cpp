#include "FtpService.hpp"
#include "Mosaic/Core/StringUtilities.hpp"

namespace Mosaic
{
    FtpService::~FtpService()
    {
        disconnect();
    }

    bool FtpService::connect(String const& host, int port, int timeoutSeconds)
    {
        if (socket.connect(host, port, timeoutSeconds))
        {
            serverHost = host;
            if (!readGreeting())
            {
                return false;
            }
            {
                std::lock_guard<std::mutex> lock(replyMutex);
                replyQueue.clear();
            }
            {
                std::lock_guard<std::mutex> l(logMutex);
                logLines.removeAll();
                logLines.append(String{"[Connected] "} + serverHost);
            }
            stopReader = false;
            if (!readerRunning)
            {
                readerRunning = true;
                controlThread = std::thread([this]()
                                            {
                                                controlLoop();
                                            });
            }

            return true;
        }
        return false;
    }

    void FtpService::disconnect()
    {
        if (socket.isConnected())
        {
            sendRaw("QUIT\r\n");
            (void)receiveLine(2);
        }
        stopReader = true;
        if (readerRunning)
        {
            if (controlThread.joinable())
            {
                controlThread.join();
            }
            readerRunning = false;
        }
        socket.close();
    }

    bool FtpService::isConnected() const
    {
        return socket.isConnected();
    }

    bool FtpService::login(String const& username, String const& password)
    {
        if (!isConnected())
        {
            return false;
        }

        String const userCmd = "USER " + username + "\r\n";
        if (!sendRaw(userCmd))
        {
            return false;
        }
        String const userResp = receiveLine();
        if (userResp.findLast("331", 0) != 0 && userResp.findLast("230", 0) != 0)
        {
            lastResponse = userResp;
            return false;
        }

        if (userResp.findLast("230", 0) == 0)
        {
            lastResponse = userResp;
            // Post-login options
            sendRaw("OPTS UTF8 ON\r\n");
            (void)receiveLine(2);
            sendRaw("TYPE I\r\n");
            (void)receiveLine(2);
            return true;
        }

        String const passCmd = "PASS " + password + "\r\n";
        if (!sendRaw(passCmd))
        {
            return false;
        }
        String const passResp = receiveLine();
        lastResponse = passResp;
        bool ok = passResp.findLast("230", 0) == 0;
        if (ok)
        {
            sendRaw("OPTS UTF8 ON\r\n");
            (void)receiveLine(2);
            sendRaw("TYPE I\r\n");
            (void)receiveLine(2);
        }
        return ok;
    }

    bool FtpService::sendRaw(String const& command)
    {
        if (!isConnected())
        {
            return false;
        }
        int const sent = socket.sendAll(command.asPointer(), command.getCount());
        if (sent == static_cast<int>(command.getCount()))
        {
            std::lock_guard<std::mutex> l(logMutex);
            String toLog = command;
            if (toLog.findLast("PASS ", 0) == 0)
            {
                toLog = "PASS ******\r\n";
            }
            else if (toLog.findLast("USER ", 0) == 0)
            {
                toLog = "USER <redacted>\r\n";
            }
            logLines.append(String{"→ "} + toLog);
            if (logLines.getCount() > 1000)
            {
                logLines.removeRange(logLines.begin(), logLines.begin() + static_cast<std::ptrdiff_t>(logLines.getCount() - 1000));
            }
        }
        return sent == static_cast<int>(command.getCount());
    }

    String FtpService::receiveLine(int timeoutSeconds)
    {
        std::unique_lock<std::mutex> lock(replyMutex);
        if (!replyCv.wait_for(
                lock, std::chrono::seconds(timeoutSeconds), [this]()
                {
                    return !replyQueue.empty();
                }))
        {
            return {};
        }
        String line = std::move(replyQueue.front());
        replyQueue.pop_front();
        lastResponse = line;
        return line;
    }

    bool FtpService::readGreeting()
    {
        String greeting;
        char buffer[1];
        while (true)
        {
            int const r = socket.recvSome(buffer, 1, 10);
            if (r <= 0)
            {
                break;
            }
            char c = buffer[0];
            if (c == '\n')
            {
                break;
            }

            if (c != '\r')
            {
                greeting.append(c);
            }
        }
        bool ok = greeting.findLast("220", 0) == 0;
        {
            std::lock_guard<std::mutex> l(logMutex);
            logLines.append(greeting);
            if (logLines.getCount() > 1000)
            {
                logLines.removeRange(logLines.begin(), logLines.begin() + static_cast<std::ptrdiff_t>(logLines.getCount() - 1000));
            }
        }
        return ok;
    }

    bool FtpService::enterPassive(String& dataHost, int& dataPort)
    {
        if (!sendRaw("EPSV\r\n"))
        {
            return false;
        }
        String resp;
        if (waitForReplyPrefix({"229", "500", "502"}, resp, 4) && resp.findLast("229", 0) == 0)
        {
            size_t l = resp.findFirstOf('(');
            size_t r = resp.findFirstOf(')');
            if (l == String::InvalidIndex || r == String::InvalidIndex || r <= l + 2)
            {
                return false;
            }
            char delim = resp[l + 1];
            size_t first = resp.findFirstOf(delim, l + 1);
            if (first == String::InvalidIndex)
            {
                return false;
            }
            size_t second = resp.findFirstOf(delim, first + 1);
            if (second == String::InvalidIndex)
            {
                return false;
            }
            size_t third = resp.findFirstOf(delim, second + 1);
            if (third == String::InvalidIndex)
            {
                return false;
            }
            size_t fourth = resp.findFirstOf(delim, third + 1);
            if (fourth == String::InvalidIndex || fourth > r)
            {
                return false;
            }

            String portStr = resp.substring(third + 1, fourth - third - 1);
            auto parsedPort = StringUtilities::tryParseUInt32(portStr);
            if (!parsedPort.hasValue())
            {
                return false;
            }
            unsigned long portVal = parsedPort.getValue();
            dataHost = serverHost;
            dataPort = static_cast<int>(portVal);
            return true;
        }

        if (!sendRaw("PASV\r\n"))
        {
            return false;
        }

        if (!waitForReplyPrefix({"227"}, resp, 4))
        {
            return false;
        }
        size_t l = resp.findFirstOf('(');
        size_t r = resp.findFirstOf(')');
        if (l == String::InvalidIndex || r == String::InvalidIndex || r <= l + 1)
        {
            return false;
        }
        String tuple = resp.substring(l + 1, r - l - 1);
        int a1, a2, a3, a4, p1, p2;
        if (sscanf(tuple.asPointer(), "%d,%d,%d,%d,%d,%d", &a1, &a2, &a3, &a4, &p1, &p2) != 6)
        {
            return false;
        }
        char hostBuf[64];
        snprintf(hostBuf, sizeof(hostBuf), "%d.%d.%d.%d", a1, a2, a3, a4);
        dataHost = hostBuf;
        dataPort = p1 * 256 + p2;
        bool isPrivate = (a1 == 10) || (a1 == 192 && a2 == 168) || (a1 == 172 && (a2 >= 16 && a2 <= 31));
        if (isPrivate)
        {
            dataHost = serverHost;
        }
        return true;
    }

    Vector<String> FtpService::list(String const& path)
    {
        Vector<String> result;

        sendRaw("PWD\r\n");
        (void)receiveLine(2);

        if (!featuresProbed && !skipFeatProbe)
        {
            sendRaw("FEAT\r\n");
            bool inMulti = false;

            for (int i = 0; i < 20; ++i)
            {
                if (cancelRequested)
                {
                    return result;
                }
                String line = receiveLine(2);
                if (line.isEmpty())
                {
                    continue;
                }
                if (line.findLast("500", 0) == 0 || line.findLast("502", 0) == 0)
                {
                    break;
                }
                if (line.findLast("211-", 0) == 0)
                {
                    inMulti = true;
                    continue;
                }
                if (line.findLast("211", 0) == 0 && inMulti)
                {
                    break;
                }
                if (line.findFirst(" MLSD") != String::InvalidIndex || line.findFirst("MLSD") != String::InvalidIndex)
                {
                    featureHasMlsd = true;
                }
            }
            featuresProbed = true;
        }

        for (int attempt = 0; attempt < 2; ++attempt)
        {
            bool const tryMlsd = (attempt == 0) && (skipFeatProbe ? preferMlsd : featureHasMlsd);

            String host;
            int port = 0;
            if (!enterPassive(host, port))
            {
                continue;
            }

            // Don't change working directory; send path with LIST/MLSD

            auto performTransfer = [&](bool connectDataFirst) -> bool
            {
                if (cancelRequested)
                {
                    return false;
                }
                Network::TcpSocket dataSocket;

                if (connectDataFirst)
                {
                    if (!dataSocket.connect(host, port, 10))
                    {
                        return false;
                    }
                }

                if (tryMlsd)
                {
                    if (!path.isEmpty() && path != "/")
                    {
                        sendRaw(String("MLSD ") + path + "\r\n");
                    }
                    else
                    {
                        sendRaw(String("MLSD\r\n"));
                    }
                }
                else
                {
                    String cmd = (path.isEmpty() || path == "/") ? String("LIST\r\n") : String("LIST ") + path + "\r\n";

                    if (!sendRaw(cmd))
                    {
                        if (connectDataFirst)
                        {
                            dataSocket.close();
                        }

                        return false;
                    }
                }

                String prelim;
                bool gotPrelim = false;
                for (int i = 0; i < 8; ++i)
                {
                    if (cancelRequested)
                    {
                        if (connectDataFirst)
                        {
                            dataSocket.close();
                        }

                        return false;
                    }
                    prelim = receiveLine(2);

                    if (prelim.isEmpty())
                    {
                        continue;
                    }

                    if (prelim.findLast("150", 0) == 0 || prelim.findLast("125", 0) == 0)
                    {
                        gotPrelim = true;
                        break;
                    }

                    if (tryMlsd && (prelim.findLast("500", 0) == 0 || prelim.findLast("502", 0) == 0))
                    {
                        break; // retry with LIST in next outer loop iteration
                    }

                    if (prelim.findLast("530", 0) == 0 || prelim.findLast("550", 0) == 0)
                    {
                        if (connectDataFirst)
                        {
                            dataSocket.close();
                        }

                        return false; // hard failure
                    }
                }
                if (!gotPrelim)
                {
                    if (connectDataFirst)
                    {
                        dataSocket.close();
                    }

                    return false;
                }

                if (!connectDataFirst)
                {
                    if (!dataSocket.connect(host, port, 10))
                    {
                        return false;
                    }
                }

                char buffer[4096];
                String currentLine;
                auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
                while (std::chrono::steady_clock::now() < deadline)
                {
                    if (cancelRequested)
                    {
                        break;
                    }
                    int const r = dataSocket.recvSome(buffer, sizeof(buffer), 3);

                    if (r <= 0)
                    {
                        continue;
                    }

                    for (int i = 0; i < r; ++i)
                    {
                        char c = buffer[i];
                        if (c == '\n')
                        {
                            if (!currentLine.isEmpty() && currentLine.back() == '\r')
                            {
                                currentLine.removeLast();
                            }
                            result.append(currentLine);
                            currentLine.removeAll();
                        }
                        else
                        {
                            currentLine.append(c);
                        }
                    }
                }
                dataSocket.close();

                if (!currentLine.isEmpty())
                {
                    if (!currentLine.isEmpty() && currentLine.back() == '\r')
                    {
                        currentLine.removeLast();
                    }
                    result.append(currentLine);
                }

                // Final server response (e.g., 226)
                String finalResp;
                for (int i = 0; i < 5; ++i)
                {
                    finalResp = receiveLine(2);

                    if (!finalResp.isEmpty())
                    {
                        break;
                    }
                }

                return !result.isEmpty();
            };

            bool ok = performTransfer(true);
            if (!ok)
            {
                result.removeAll();
                ok = performTransfer(false);
            }

            if (ok)
            {
                break;
            }
        }

        return result;
    }

    Vector<FtpService::FtpEntry> FtpService::listEntries(String const& path)
    {
        Vector<String> lines = list(path);
        Vector<FtpEntry> entries;
        entries.reserve(lines.getCount());

        for (auto const& line : lines)
        {
            if (line.isEmpty())
            {
                continue;
            }
            FtpEntry e;
            // Try MLSD facts format first: "type=dir;size=...;modify=...; name"
            bool parsed = false;
            size_t eqPos = line.findFirstOf('=');
            size_t semiPos = line.findFirstOf(';');
            if (eqPos != String::InvalidIndex && semiPos != String::InvalidIndex && eqPos < semiPos)
            {
                size_t nameSep = line.findFirstOf(' ');
                size_t lastSemi = line.findLastOf(';');
                if (nameSep != String::InvalidIndex && lastSemi != String::InvalidIndex && nameSep > lastSemi)
                {
                    String facts = line.substring(0, nameSep);
                    String name = line.substring(nameSep + 1);
                    e.name = name;
                    size_t start = 0;
                    while (start < facts.getCount())
                    {
                        size_t sep = facts.findFirstOf('=', start);
                        if (sep == String::InvalidIndex)
                        {
                            break;
                        }
                        size_t end = facts.findFirstOf(';', sep);
                        String key = String(facts.substring(start, sep - start));
                        String value = end == String::InvalidIndex ? String(facts.substring(sep + 1)) : String(facts.substring(sep + 1, end - sep - 1));
                        for (auto& ch : key)
                        {
                            ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
                        }

                        if (key == "type")
                        {
                            e.isDirectory = (value == "dir" || value == "cdir" || value == "pdir");
                        }
                        else if (key == "size")
                        {
                            auto parsed = StringUtilities::tryParseUInt64(value);
                            e.size = parsed.getValueOr(0ULL);
                        }
                        else if (key == "modify")
                        {
                            e.date = value;
                        }

                        if (end == String::InvalidIndex)
                        {
                            break;
                        }
                        start = end + 1;
                        while (start < facts.getCount() && facts[start] == ' ')
                        {
                            ++start;
                        }
                    }
                    parsed = true;
                }
            }

            if (parsed)
            {
                if (!e.name.isEmpty())
                {
                    entries.append(std::move(e));
                }
                continue;
            }
            e.isDirectory = (!line.isEmpty() && line[0] == 'd');

            // Split into tokens to get size/date/name (best-effort)
            Vector<String> tokens;
            tokens.reserve(12);
            String current;

            for (char c : line)
            {
                if (c == ' ')
                {
                    if (!current.isEmpty())
                    {
                        tokens.append(current);
                        current.removeAll();
                    }
                }
                else
                {
                    current.append(c);
                }
            }

            if (!current.isEmpty())
            {
                tokens.append(current);
            }

            if (tokens.getCount() >= 9)
            {
                // size is often at index 4 (permissions, links, owner, group, size,...)
                // but layout varies; attempt to find a numeric token before the month
                size_t sizeIndex = 0;
                size_t monthIndex = 0;
                static const char* months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
                auto isMonth = [&](String const& t) -> bool
                {
                    for (auto m : months)
                    {
                        if (t == m)
                        {
                            return true;
                        }
                    }

                    return false;
                };

                for (size_t i = 1; i + 3 < tokens.getCount(); ++i)
                {
                    bool allDigits = true;

                    for (char ch : tokens[i])
                    {
                        bool isDigit = std::isdigit(static_cast<unsigned char>(ch)) != 0;
                        if (!isDigit)
                        {
                            allDigits = false;
                            break;
                        }
                    }

                    if (isMonth(tokens[i + 1]) && allDigits)
                    {
                        sizeIndex = i;
                        monthIndex = i + 1;
                        break;
                    }
                }
                if (monthIndex == 0)
                {
                    // Fallback: scan for month token
                    for (size_t i = 0; i < tokens.getCount(); ++i)
                    {
                        if (isMonth(tokens[i]))
                        {
                            monthIndex = i;
                            break;
                        }
                    }
                }
                if (sizeIndex > 0)
                {
                    e.size = 0;
                    auto parsed = StringUtilities::tryParseUInt64(tokens[sizeIndex]);
                    e.size = parsed.getValueOr(0ULL);
                }

                if (monthIndex > 0 && monthIndex + 2 < tokens.getCount())
                {
                    e.date = tokens[monthIndex] + " " + tokens[monthIndex + 1] + " " + tokens[monthIndex + 2];
                    // name is after date/time; reconstruct from remaining tokens
                    String name;

                    for (size_t i = monthIndex + 3; i < tokens.getCount(); ++i)
                    {
                        if (!name.isEmpty())
                        {
                            name += " ";
                        }
                        name += tokens[i];
                    }
                    e.name = name;
                }
                else
                {
                    // Fallback: take last token as name
                    e.name = tokens.back();
                }
            }
            else
            {
                e.name = line;
            }

            if (!e.name.isEmpty())
            {
                entries.append(std::move(e));
            }
        }
        return entries;
    }

    void FtpService::controlLoop()
    {
        String line;
        line.reserve(1024);
        char buffer[4096];
        while (!stopReader)
        {
            int const r = socket.recvSome(buffer, sizeof(buffer), 1);
            if (r <= 0)
            {
                if (!socket.isConnected())
                {
                    break;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
                continue;
            }
            for (int i = 0; i < r; ++i)
            {
                char c = buffer[i];
                if (c == '\n')
                {
                    if (!line.isEmpty())
                    {
                        {
                            std::lock_guard<std::mutex> lock(replyMutex);
                            replyQueue.push_back(line);

                            if (replyQueue.size() > 200)
                            {
                                while (replyQueue.size() > 200)
                                {
                                    replyQueue.pop_front();
                                }
                            }
                        }
                        replyCv.notify_one();
                        {
                            std::lock_guard<std::mutex> l(logMutex);
                            logLines.append(line);

                            if (logLines.getCount() > 1000)
                            {
                                logLines.removeRange(logLines.begin(), logLines.begin() + static_cast<std::ptrdiff_t>(logLines.getCount() - 1000));
                            }
                        }
                    }
                    line.removeAll();
                }
                else if (c != '\r')
                {
                    line.append(c);
                }
            }
        }
    }

    bool FtpService::waitForReplyPrefix(std::initializer_list<char const*> prefixes, String& line, int timeoutSeconds)
    {
        auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(timeoutSeconds);
        while (std::chrono::steady_clock::now() < deadline)
        {
            line = receiveLine(1);
            if (line.isEmpty())
            {
                continue;
            }
            for (auto* p : prefixes)
            {
                if (line.findLast(p, 0) == 0)
                {
                    return true;
                }
            }
        }
        return false;
    }

    Vector<String> FtpService::copyLog()
    {
        std::lock_guard<std::mutex> l(logMutex);
        return logLines;
    }

    void FtpService::clearLog()
    {
        std::lock_guard<std::mutex> l(logMutex);
        logLines.removeAll();
    }

    bool FtpService::cwd(String const& path)
    {
        if (!sendRaw(String("CWD ") + path + "\r\n"))
        {
            return false;
        }
        String resp = receiveLine();
        lastResponse = resp;
        return resp.findLast("250", 0) == 0;
    }

    String FtpService::pwd()
    {
        if (!sendRaw("PWD\r\n"))
        {
            return {};
        }
        String resp = receiveLine();
        lastResponse = resp;
        // Response like: 257 "/path" is current directory
        size_t firstQuote = resp.findFirstOf('"');
        if (firstQuote != String::InvalidIndex)
        {
            size_t secondQuote = resp.findFirstOf('"', firstQuote + 1);
            if (secondQuote != String::InvalidIndex && secondQuote > firstQuote)
            {
                return resp.substring(firstQuote + 1, secondQuote - firstQuote - 1);
            }
        }
        return {};
    }
}
