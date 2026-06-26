#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Storage/FileUtilities.hpp"

#include <fstream>
#include <iostream>
#include <print>
#include <sstream>

// 3. Platform-specific
#if defined(__APPLE__) || defined(__linux__)
#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <termios.h>
#include <unistd.h>
#endif

// 4. External libraries
#include <nlohmann/json.hpp>

namespace Mosaic
{
    struct LogEntry
    {
        String direction;  // "in" or "out"
        String text;
    };

    struct CliState
    {
        String lastHost = "127.0.0.1";
        int lastPort = 8080;
        Vector<String> history;
        Vector<LogEntry> logs;
        usize maxHistory = 100;
        usize maxLogs = 300;
        String stateFilePath;
        String commandsFilePath;
        String logsFilePath;
    };

    CliState g_state;

    void clampHistory()
    {
        while (g_state.history.getCount() > g_state.maxHistory)
        {
            g_state.history.removeAt(g_state.history.begin());
        }
    }

    void clampLogs()
    {
        while (g_state.logs.getCount() > g_state.maxLogs)
        {
            g_state.logs.removeAt(g_state.logs.begin());
        }
    }

    void saveState()
    {
        if (g_state.stateFilePath.isEmpty())
        {
            return;
        }

        nlohmann::json json;
        json["lastConnection"]["host"] = g_state.lastHost;
        json["lastConnection"]["port"] = g_state.lastPort;

        try
        {
            std::ofstream ofs(g_state.stateFilePath.stdString());
            if (ofs.is_open())
            {
                ofs << json.dump(2);
            }
        }
        catch (...)
        {
        }

        // Save commands
        if (!g_state.commandsFilePath.isEmpty())
        {
            try
            {
                nlohmann::json cmds = nlohmann::json::array();
                for (auto const& c : g_state.history)
                {
                    cmds.push_back(c);
                }

                std::ofstream ofs(g_state.commandsFilePath.stdString());
                if (ofs.is_open())
                {
                    ofs << cmds.dump(2);
                }
            }
            catch (...)
            {
            }
        }

        // Save logs
        if (!g_state.logsFilePath.isEmpty())
        {
            try
            {
                nlohmann::json logs = nlohmann::json::array();
                for (auto const& e : g_state.logs)
                {
                    nlohmann::json item;
                    item["dir"] = e.direction;
                    item["text"] = e.text;
                    logs.push_back(item);
                }
                std::ofstream ofs(g_state.logsFilePath.stdString());
                if (ofs.is_open())
                {
                    ofs << logs.dump(2);
                }
            }
            catch (...)
            {
            }
        }
    }

    void loadState()
    {
        g_state.history.removeAll();
        g_state.logs.removeAll();

        if (g_state.stateFilePath.isEmpty() || !FileUtilities::exists(Path(g_state.stateFilePath)))
        {
            return;
        }

        try
        {
            std::ifstream ifs(g_state.stateFilePath.stdString());
            if (!ifs.is_open())
            {
                return;
            }
            std::stringstream buffer;
            buffer << ifs.rdbuf();
            auto json = nlohmann::json::parse(buffer.str());

            if (json.contains("lastConnection"))
            {
                g_state.lastHost = json["lastConnection"].value("host", g_state.lastHost);
                g_state.lastPort = json["lastConnection"].value("port", g_state.lastPort);
            }

            clampHistory();
            clampLogs();
        }
        catch (...)
        {
        }

        // Load commands
        if (!g_state.commandsFilePath.isEmpty() && FileUtilities::exists(Path(g_state.commandsFilePath)))
        {
            try
            {
                std::ifstream ifs(g_state.commandsFilePath.stdString());
                if (ifs.is_open())
                {
                    std::stringstream ss;
                    ss << ifs.rdbuf();
                    auto arr = nlohmann::json::parse(ss.str());

                    if (arr.is_array())
                    {
                        for (auto const& h : arr)
                            g_state.history.append(h.get<String>());
                    }
                }
            }
            catch (...)
            {
            }
        }

        // Load logs
        if (!g_state.logsFilePath.isEmpty() && FileUtilities::exists(Path(g_state.logsFilePath)))
        {
            try
            {
                std::ifstream ifs(g_state.logsFilePath.stdString());
                if (ifs.is_open())
                {
                    std::stringstream ss;
                    ss << ifs.rdbuf();
                    auto arr = nlohmann::json::parse(ss.str());

                    if (arr.is_array())
                    {
                        for (auto const& item : arr)
                        {
                            LogEntry e;
                            e.direction = item.value("dir", "out");
                            e.text = item.value("text", "");
                            g_state.logs.append(std::move(e));
                        }
                    }
                }
            }
            catch (...)
            {
            }
        }
    }

    void addLog(String const& dir, String const& text)
    {
        g_state.logs.append({dir, text});
        clampLogs();
        saveState();
    }

    struct HttpResult
    {
        int statusCode = 0;
        String statusMessage;
        String body;
    };

    Vector<String> split(String const& line)
    {
        std::string lineStr = line.stdString();
        Vector<String> tokens;
        std::istringstream iss(lineStr);
        std::string token;
        while (iss >> token)
        {
            tokens.append(token);
        }
        return tokens;
    }

    int connectTcp(String const& host, int port)
    {
        addrinfo hints{};
        hints.ai_family = AF_UNSPEC;
        hints.ai_socktype = SOCK_STREAM;

        addrinfo* result = nullptr;
        String portStr = StringUtilities::toString(port);
        if (getaddrinfo(host.asPointer(), portStr.asPointer(), &hints, &result) != 0)
        {
            return -1;
        }

        int sock = -1;
        for (addrinfo* rp = result; rp != nullptr; rp = rp->ai_next)
        {
            sock = static_cast<int>(socket(rp->ai_family, rp->ai_socktype, rp->ai_protocol));
            if (sock == -1)
            {
                continue;
            }

            if (connect(sock, rp->ai_addr, rp->ai_addrlen) == 0)
            {
                break;
            }

            close(sock);
            sock = -1;
        }

        freeaddrinfo(result);
        return sock;
    }

    Optional<HttpResult> httpRequest(String const& host,
                                     int port,
                                     String const& method,
                                     String const& path,
                                     String const& body = String(),
                                     String const& contentType = "application/json")
    {
        int const sock = connectTcp(host, port);
        if (sock < 0)
        {
            std::cerr << "Failed to connect to " << host << ":" << port << "\n";
            return std::nullopt;
        }

        std::ostringstream req;
        req << method << " " << path << " HTTP/1.1\r\n";
        req << "Host: " << host << "\r\n";
        req << "Connection: close\r\n";
        req << "Accept: application/json\r\n";

        if (!body.isEmpty())
        {
            req << "Content-Type: " << contentType << "\r\n";
            req << "Content-Length: " << body.getCount() << "\r\n\r\n";
            req << body;
        }
        else
        {
            req << "\r\n";
        }
        String const requestStr = req.str();
        ssize_t sent = send(sock, requestStr.asPointer(), requestStr.getCount(), 0);
        if (sent < 0)
        {
            std::cerr << "Failed to send request\n";
            close(sock);
            return std::nullopt;
        }

        String response;
        char buffer[4096];
        while (true)
        {
            ssize_t const n = recv(sock, buffer, sizeof(buffer), 0);
            if (n <= 0)
            {
                break;
            }
            response.append(buffer, static_cast<usize>(n));
        }

        close(sock);

        // Parse response
        HttpResult result;
        usize const statusEnd = response.findFirst("\r\n");
        if (statusEnd == String::noPosition)
        {
            return std::nullopt;
        }

        String const statusLine = response.substring(0, statusEnd);
        {
            std::istringstream ss(statusLine.stdString());
            std::string httpVersion;
            ss >> httpVersion;
            ss >> result.statusCode;

            std::string statusMessage;
            std::getline(ss, statusMessage);
            result.statusMessage = statusMessage.data();
            StringUtilities::trim(result.statusMessage);
        }

        usize const headerEnd = response.findFirst("\r\n\r\n");
        if (headerEnd == String::noPosition)
        {
            return std::nullopt;
        }

        result.body = response.substring(headerEnd + 4);
        return result;
    }

    Optional<HttpResult> httpGet(String const& host, int port, String const& path)
    {
        return httpRequest(host, port, "GET", path);
    }

    Optional<HttpResult> httpDelete(String const& host, int port, String const& path)
    {
        return httpRequest(host, port, "DELETE", path);
    }

    void printJsonPretty(String const& jsonText)
    {
        try
        {
            auto json = nlohmann::json::parse(jsonText);
            std::println("{}", json.dump(2));
        }
        catch (...)
        {
            std::println("{}", jsonText);
        }
    }

    void printExtensionsTable(nlohmann::json const& data)
    {
        if (!data.is_array())
        {
            std::println("No extensions.");
            return;
        }

        std::println("id                              | title                          | version | ratings | downloads");
        std::println("---------------------------------|---------------------------------|---------|---------|----------");

        for (auto const& item : data)
        {
            String id = item.value("id", "");
            String title = item.value("title", item.value("name", ""));
            String version = item.value("version", "");
            int ratingCount = item.value("ratingCount", 0);
            int downloadCount = item.value("downloadCount", 0);

            if (title.getCount() > 33)
            {
                title = title.substring(0, 30) + "...";
            }

            std::print("{}", id);
            if (id.getCount() < 33)
            {
                std::print("{}", String(33 - id.getCount(), ' '));
            }
            std::print(" | ");

            std::print("{}", title);
            if (title.getCount() < 31)
            {
                std::print("{}", String(31 - title.getCount(), ' '));
            }
            std::print(" | ");

            std::print("{}", version);
            if (version.getCount() < 7)
            {
                std::print("{}", String(7 - version.getCount(), ' '));
            }
            std::print(" | ");

            String ratingsStr = StringUtilities::toString(ratingCount);
            std::print("{}", ratingsStr);
            if (ratingsStr.getCount() < 7)
            {
                std::print("{}", String(7 - ratingsStr.getCount(), ' '));
            }
            std::print(" | ");

            std::println("{}", downloadCount);
        }
    }

    String urlEncode(String const& s)
    {
        static char const hex[] = "0123456789ABCDEF";
        String out;
        for (unsigned char c : s)
        {
            if ((c >= 'A' && c <= 'Z') ||
                (c >= 'a' && c <= 'z') ||
                (c >= '0' && c <= '9') ||
                c == '-' || c == '_' || c == '.' || c == '~')
            {
                out.append(static_cast<char>(c));
            }
            else if (c == ' ')
            {
                out.append('+');
            }
            else
            {
                out.append('%');
                out.append(hex[(c >> 4) & 0xF]);
                out.append(hex[c & 0xF]);
            }
        }
        return out;
    }

#if defined(__APPLE__) || defined(__linux__)
    struct RawModeGuard
    {
        bool active = false;
        termios original;

        bool enable()
        {
            if (!isatty(STDIN_FILENO))
            {
                return false;
            }

            if (tcgetattr(STDIN_FILENO, &original) == -1)
            {
                return false;
            }

            termios raw = original;
            raw.c_lflag &= static_cast<unsigned long>(~(ECHO | ICANON | IEXTEN | ISIG));
            raw.c_iflag &= static_cast<unsigned long>(~(IXON | ICRNL));
            raw.c_oflag &= static_cast<unsigned long>(~(OPOST));
            raw.c_cc[VMIN] = 1;
            raw.c_cc[VTIME] = 0;

            if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) == -1)
            {
                return false;
            }

            active = true;
            return true;
        }

        ~RawModeGuard()
        {
            if (active)
            {
                tcsetattr(STDIN_FILENO, TCSAFLUSH, &original);
            }
        }
    };

    void redrawPrompt(String const& prompt, String const& buffer, usize cursor)
    {
        std::print("\r{}{}\x1b[K", prompt, buffer);
        usize const tail = buffer.getCount() > cursor ? (buffer.getCount() - cursor) : 0;
        if (tail > 0)
        {
            std::print("\x1b[{}D", tail);  // move cursor left by tail
        }
        std::fflush(stdout);
    }

    bool readLineWithHistory(String const& prompt,
                             Vector<String>& history,
                             String& out)
    {
        RawModeGuard guard;
        bool useRaw = guard.enable();

        std::string outStr;
        if (!useRaw)
        {
            std::print("{}", prompt);
            std::fflush(stdout);
            if (!std::getline(std::cin, outStr))
            {
                return false;
            }

            out = String(outStr);
            return true;
        }

        String buffer;
        usize cursor = 0;
        int historyIndex = static_cast<int>(history.getCount());

        std::print("{}", prompt);
        std::fflush(stdout);

        while (true)
        {
            char c = 0;
            ssize_t n = ::read(STDIN_FILENO, &c, 1);
            if (n <= 0)
            {
                return false;
            }

            if (c == '\r' || c == '\n')
            {
                std::println("\r");
                out = buffer;
                if (!out.isEmpty())
                {
                    history.append(out);
                }
                return true;
            }
            else if (c == 3)
            {
                // Ctrl+C (SIGINT), treat as exit from REPL
                std::println("\r");
                return false;
            }
            else if (c == 127 || c == '\b')
            {
                if (cursor > 0 && !buffer.isEmpty())
                {
                    buffer.removeAt(buffer.begin() + static_cast<long>(cursor - 1));
                    cursor--;
                    redrawPrompt(prompt, buffer, cursor);
                }
            }
            else if (c == '\x1b')
            {
                char seq[2] = {0, 0};
                if (::read(STDIN_FILENO, &seq[0], 1) <= 0)
                    continue;
                if (::read(STDIN_FILENO, &seq[1], 1) <= 0)
                    continue;

                if (seq[0] == '[')
                {
                    if (seq[1] == 'A')
                    {
                        if (historyIndex > 0)
                        {
                            historyIndex--;
                            buffer = history[historyIndex];
                            cursor = buffer.getCount();
                            redrawPrompt(prompt, buffer, cursor);
                        }
                    }
                    else if (seq[1] == 'B')
                    {
                        if (historyIndex < static_cast<int>(history.getCount()) - 1)
                        {
                            historyIndex++;
                            buffer = history[historyIndex];
                        }
                        else
                        {
                            historyIndex = static_cast<int>(history.getCount());
                            buffer.removeAll();
                        }
                        cursor = buffer.getCount();
                        redrawPrompt(prompt, buffer, cursor);
                    }
                    else if (seq[1] == 'C')
                    {
                        // Right arrow
                        if (cursor < buffer.getCount())
                        {
                            cursor++;
                            redrawPrompt(prompt, buffer, cursor);
                        }
                    }
                    else if (seq[1] == 'D')
                    {
                        // Left arrow
                        if (cursor > 0)
                        {
                            cursor--;
                            redrawPrompt(prompt, buffer, cursor);
                        }
                    }
                }
            }
            else if (isprint(static_cast<unsigned char>(c)))
            {
                buffer.insert(buffer.begin() + static_cast<long>(cursor), c);
                cursor++;
                redrawPrompt(prompt, buffer, cursor);
            }
        }
    }
#endif

    void printHelp()
    {
        std::println("Mosaic Server CLI (interactive)");
        std::println("");
        std::println("Commands:");
        std::println("  help                    Show this help");
        std::println("  connect <host> <port>   Change target server");
        std::println("  health                  GET /api/v1/health");
        std::println("  info                    GET /api/v1/info");
        std::println("  version                 GET /api/v1/version");
        std::println("  get <path>              GET arbitrary path (e.g. /api/v1/extensions)");
        std::println("  extensions              List extensions");
        std::println("  search <query>          Search extensions by text");
        std::println("  delete-extension <id>   Delete extension by id");
        std::println("  users                   List users (admin)");
        std::println("  user <email>            Get user (admin)");
        std::println("  delete-user <email>     Delete user (admin)");
        std::println("  clear                   Clear screen and logs");
        std::println("  clear-history           Clear command history");
        std::println("  exit | quit             Leave the CLI");
    }
}

int main(int argc, char* argv[])
{
    using namespace Mosaic;

    [[maybe_unused]] int const argCount = argc;
    [[maybe_unused]] char const* const programName = argv[0];

    // Initialize state path
    {
        auto sys = Mosaic::SystemService::make();
        String appData = sys ? sys->getAppDataDirectory("MosaicServerCLI") : String(".");
        try
        {
            FileUtilities::createDirectories(Path(appData));
        }
        catch (...)
        {
        }
        g_state.stateFilePath = (Path(appData) / "settings.json").string();
        g_state.commandsFilePath = (Path(appData) / ".commands.json").string();
        g_state.logsFilePath = (Path(appData) / ".logs.json").string();
        loadState();
    }

    String host = g_state.lastHost;
    int port = g_state.lastPort;

    std::println("MosaicServerCLI - interactive mode");
    std::println("Target: {}:{}", host, port);
    std::println("Type 'help' for commands.");

    // Auto-connect to default target and display status
    {
        auto const res = httpGet(host, port, "/api/v1/info");
        if (res)
        {
            try
            {
                auto json = nlohmann::json::parse(res->body);
                String name;
                String version;
                if (json.contains("data"))
                {
                    name = json["data"].value("name", "");
                    version = json["data"].value("version", "");
                }
                if (!name.isEmpty() || !version.isEmpty())
                {
                    std::println("Connected to {} at {}:{}", (name.isEmpty() ? String("server") : name) + (version.isEmpty() ? String("") : (" v" + version)), host, port);
                }
                else
                {
                    std::println("Connected ({} {})", res->statusCode, res->statusMessage);
                }
            }
            catch (...)
            {
                std::println("Connected ({} {})", res->statusCode, res->statusMessage);
            }
        }
        else
        {
            std::println("Server not reachable at {}:{}. Use 'connect <host> <port>'.", host, port);
        }
    }

    // Print restored logs in gray
    if (!g_state.logs.isEmpty())
    {
        for (auto const& e : g_state.logs)
        {
            std::println("\x1b[90m{}{}\x1b[0m", (e.direction == "in" ? "> " : ""), e.text);
        }
        std::println("");
    }

    // Initialize interactive history from persisted commands
    String line;
    Vector<String> history;
    if (!g_state.history.isEmpty())
    {
        history = g_state.history;
    }
    while (true)
    {
#if defined(__APPLE__) || defined(__linux__)
        if (!readLineWithHistory("mosaic> ", history, line))
        {
            break;
        }
#else
        std::print("mosaic> ");
        if (!std::getline(std::cin, line))
        {
            break;
        }
#endif

        String const trimmed = StringUtilities::trimmed(line);
        if (trimmed.isEmpty())
        {
            continue;
        }

        auto const tokens = split(trimmed);
        String const& cmd = tokens[0];

        if (cmd == "exit" || cmd == "quit")
        {
            break;
        }
        else if (cmd == "help")
        {
            printHelp();
        }
        else if (cmd == "connect")
        {
            if (tokens.getCount() < 3)
            {
                std::println("Usage: connect <host> <port>");
                continue;
            }

            host = tokens[1];
            try
            {
                if (auto v = StringUtilities::tryParseInt32(tokens[2]))
                {
                    port = *v;
                }
            }
            catch (...)
            {
                std::println("Invalid port");
                continue;
            }

            std::println("Target updated: {}:{}", host, port);
            g_state.lastHost = host;
            g_state.lastPort = port;
            saveState();
        }
        else if (cmd == "clear")
        {
            // Clear screen and logs
            std::print("\x1b[2J\x1b[H");
            g_state.logs.removeAll();
            saveState();
            continue;
        }
        else if (cmd == "clear-history")
        {
            g_state.history.removeAll();
            history.removeAll();
            saveState();
            std::println("History cleared");
            continue;
        }
        else if (cmd == "health")
        {
            auto const res = httpGet(host, port, "/api/v1/health");
            if (!res)
            {
                std::println("Request failed");
                continue;
            }
            std::stringstream out;
            out << res->statusCode << " " << res->statusMessage << "\n";
            out << res->body << "\n";
            std::print("{}", out.str());
            addLog("out", out.str());
        }
        else if (cmd == "info")
        {
            auto const res = httpGet(host, port, "/api/v1/info");
            if (!res)
            {
                std::println("Request failed");
                continue;
            }
            std::stringstream out;
            out << res->statusCode << " " << res->statusMessage << "\n";
            std::print("{}", out.str());
            addLog("out", out.str());
            printJsonPretty(res->body);
            addLog("out", res->body);
        }
        else if (cmd == "version")
        {
            auto const res = httpGet(host, port, "/api/v1/version");
            if (!res)
            {
                std::println("Request failed");
                continue;
            }
            std::stringstream out;
            out << res->statusCode << " " << res->statusMessage << "\n";
            std::print("{}", out.str());
            addLog("out", out.str());
            printJsonPretty(res->body);
            addLog("out", res->body);
        }
        else if (cmd == "get")
        {
            if (tokens.getCount() < 2)
            {
                std::println("Usage: get <path>");
                continue;
            }

            String const& path = tokens[1];
            auto const res = httpGet(host, port, path);
            if (!res)
            {
                std::println("Request failed");
                continue;
            }
            std::stringstream out;
            out << res->statusCode << " " << res->statusMessage << "\n";
            std::print("{}", out.str());
            addLog("out", out.str());
            printJsonPretty(res->body);
            addLog("out", res->body);
        }
        else if (cmd == "extensions")
        {
            auto const res = httpGet(host, port, "/api/v1/extensions");
            if (!res)
            {
                std::println("Request failed");
                continue;
            }

            try
            {
                auto json = nlohmann::json::parse(res->body);
                if (json.contains("data"))
                {
                    printExtensionsTable(json["data"]);
                }
                else
                {
                    printJsonPretty(res->body);
                }
                addLog("out", res->body);
            }
            catch (...)
            {
                printJsonPretty(res->body);
                addLog("out", res->body);
            }
        }
        else if (cmd == "search")
        {
            if (tokens.getCount() < 2)
            {
                std::println("Usage: search <query>");
                continue;
            }

            // Reconstruct the query from the original line minus the command
            String query = trimmed.substring(String("search").getCount());
            // trim leading spaces
            while (!query.isEmpty() && (query.front() == ' ' || query.front() == '\t'))
            {
                query.removeAt(query.begin());
            }

            auto const path = String("/api/v1/search?q=") + urlEncode(query);
            auto const res = httpGet(host, port, path);
            if (!res)
            {
                std::println("Request failed");
                continue;
            }

            try
            {
                auto json = nlohmann::json::parse(res->body);
                if (json.contains("data"))
                {
                    printExtensionsTable(json["data"]);
                }
                else
                {
                    printJsonPretty(res->body);
                }
                addLog("out", res->body);
            }
            catch (...)
            {
                printJsonPretty(res->body);
                addLog("out", res->body);
            }
        }
        else if (cmd == "delete-extension")
        {
            if (tokens.getCount() < 2)
            {
                std::println("Usage: delete-extension <id>");
                continue;
            }

            String const& id = tokens[1];
            auto const res = httpDelete(host, port, "/api/v1/extensions/" + id);
            if (!res)
            {
                std::println("Request failed");
                continue;
            }

            std::stringstream out;
            out << res->statusCode << " " << res->statusMessage << "\n";
            std::print("{}", out.str());
            addLog("out", out.str());
            printJsonPretty(res->body);
            addLog("out", res->body);
        }
        else if (cmd == "users")
        {
            auto const res = httpGet(host, port, "/api/v1/admin/users");
            if (!res)
            {
                std::println("Request failed");
                continue;
            }
            std::stringstream out;
            out << res->statusCode << " " << res->statusMessage << "\n";
            std::print("{}", out.str());
            addLog("out", out.str());
            printJsonPretty(res->body);
            addLog("out", res->body);
        }
        else if (cmd == "user")
        {
            if (tokens.getCount() < 2)
            {
                std::println("Usage: user <email>");
                continue;
            }

            String email = tokens[1];
            auto const path = String("/api/v1/admin/users/") + email;
            auto const res = httpGet(host, port, path);
            if (!res)
            {
                std::println("Request failed");
                continue;
            }
            std::stringstream out;
            out << res->statusCode << " " << res->statusMessage << "\n";
            std::print("{}", out.str());
            addLog("out", out.str());
            printJsonPretty(res->body);
            addLog("out", res->body);
        }
        else if (cmd == "delete-user")
        {
            if (tokens.getCount() < 2)
            {
                std::println("Usage: delete-user <email>");
                continue;
            }

            String email = tokens[1];
            auto const path = String("/api/v1/admin/users/") + email;
            auto const res = httpDelete(host, port, path);
            if (!res)
            {
                std::println("Request failed");
                continue;
            }
            std::stringstream out;
            out << res->statusCode << " " << res->statusMessage << "\n";
            std::print("{}", out.str());
            addLog("out", out.str());
            printJsonPretty(res->body);
            addLog("out", res->body);
        }
        else
        {
            std::println("Unknown command. Type 'help'.");
        }

        // Record input command into state history and logs
        addLog("in", trimmed);
        if (!trimmed.isEmpty())
        {
            g_state.history.append(trimmed);
            clampHistory();
            saveState();
        }
    }

    return 0;
}
