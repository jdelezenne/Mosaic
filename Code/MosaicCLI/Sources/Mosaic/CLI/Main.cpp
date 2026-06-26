#include "Mosaic/Commands/CommandService.hpp"
#include "Mosaic/Core/ConsoleLogTarget.hpp"
#include "Mosaic/Core/CoreModule.hpp"
#include "Mosaic/Core/FileLogTarget.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Core/Vector.hpp"
#include "Mosaic/Data/DataService.hpp"
#include "Mosaic/Extensions/ExtensionService.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ConsoleService.hpp"
#include "Mosaic/Services/ConsoleWriter.hpp"
#include "Mosaic/Services/HistoryService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/Storage/Path.hpp"

#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <print>

#if defined(__APPLE__) || defined(__linux__)
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>
#endif

namespace Mosaic
{
    using Logging::Logger;

    std::unique_ptr<CoreModule> coreModule;

    void saveHistoryToDisk(SystemService* systemService, Vector<String> const& history);

    static volatile sig_atomic_t gCliTerminateRequested = 0;
    static Vector<String>* gCliHistory = nullptr;
    static SystemService* gCliSystemService = nullptr;
    static Data::DataService* gCliDataService = nullptr;

    static void handleSignal(int)
    {
        gCliTerminateRequested = 1;
        if (gCliSystemService != nullptr && gCliHistory != nullptr)
        {
            saveHistoryToDisk(gCliSystemService, *gCliHistory);
        }
        // Session persistence is handled by CoreModule based on settings
#if defined(__APPLE__) || defined(__linux__)
        _Exit(130);
#else
        _exit(130);
#endif
    }

    static Logging::Level parseLogLevel(String const& s, Logging::Level fallback)
    {
        String lower = StringUtilities::toLower(s);
        if (lower == "debug")
        {
            return Logging::Level::Debug;
        }

        if (lower == "info")
        {
            return Logging::Level::Info;
        }

        if (lower == "warning" || lower == "warn")
        {
            return Logging::Level::Warning;
        }

        if (lower == "error")
        {
            return Logging::Level::Error;
        }

        if (lower == "critical" || lower == "fatal")
        {
            return Logging::Level::Critical;
        }
        return fallback;
    }

    struct CliOptions
    {
        bool logConsole = false;
        bool quiet = false;
        String logFileOverride; // empty means use default location
        Logging::Level fileLevel = Logging::Level::Info;
        bool hasConsoleLevel = false;
        Logging::Level consoleLevel = Logging::Level::Info;
        bool hasBootScript = false;
        String bootScript; // absolute path or app-data relative
    };

    static CliOptions parseArgs(int argc, char* argv[])
    {
        CliOptions opts;
        for (int i = 1; i < argc; ++i)
        {
            String arg = argv[i];
            if (arg == "--quiet")
            {
                opts.quiet = true;
                continue;
            }

            if (arg == "--log-console")
            {
                opts.logConsole = true;
                continue;
            }

            if (arg == "--log-level" && i + 1 < argc)
            {
                opts.fileLevel = parseLogLevel(argv[++i], opts.fileLevel);
                continue;
            }

            if (arg == "--console-log-level" && i + 1 < argc)
            {
                opts.hasConsoleLevel = true;
                opts.consoleLevel = parseLogLevel(argv[++i], opts.consoleLevel);
                continue;
            }

            if (arg == "--log-file" && i + 1 < argc)
            {
                opts.logFileOverride = argv[++i];
                continue;
            }

            if (arg == "--boot")
            {
                opts.hasBootScript = true;
                if (i + 1 < argc)
                {
                    String next = argv[i + 1];

                    if (!next.isEmpty() && next.front() != '-')
                    {
                        opts.bootScript = next;
                        ++i;
                    }
                    else
                    {
                        opts.bootScript = "boot.txt";
                    }
                }
                else
                {
                    opts.bootScript = "boot.txt";
                }
                continue;
            }
        }
        return opts;
    }

    static void setupLoggingTargets(SystemService* systemService, CliOptions const& opts)
    {
        // Always initialize file logging (default location if not overridden)
        Path logFilePath;
        if (!opts.logFileOverride.isEmpty())
        {
            logFilePath = Path(opts.logFileOverride);
        }
        else
        {
            String const appData = (systemService != nullptr) ? systemService->getAppDataDirectory("MosaicCLI") : String();
            Path logDir = Path(appData) / "logs";
            FileUtilities::createDirectories(logDir);
            logFilePath = logDir / "MosaicCLI.log";
        }

        auto fileTarget = std::make_shared<Logging::FileLogTarget>(logFilePath);
        fileTarget->setMinimumLevel(opts.fileLevel);
        Logger::get().addTarget(fileTarget);

        if (opts.logConsole && !opts.quiet)
        {
            auto consoleTarget = std::make_shared<Logging::ConsoleLogTarget>();
            if (opts.hasConsoleLevel)
            {
                consoleTarget->setMinimumLevel(opts.consoleLevel);
            }
            Logger::get().addTarget(consoleTarget);
        }
    }

    struct RawModeGuard
    {
        bool enabled = false;
#if defined(__APPLE__) || defined(__linux__)
        termios oldt{};
#endif

        bool enable()
        {
#if defined(__APPLE__) || defined(__linux__)
            if (isatty(STDIN_FILENO) == 0)
            {
                return false;
            }
            termios newt{};
            if (tcgetattr(STDIN_FILENO, &oldt) != 0)
            {
                return false;
            }
            newt = oldt;
            newt.c_lflag &= ~(ICANON | ECHO);
            if (tcsetattr(STDIN_FILENO, TCSANOW, &newt) != 0)
            {
                return false;
            }
            enabled = true;
            return true;
#else
            return false;
#endif
        }

        ~RawModeGuard()
        {
#if defined(__APPLE__) || defined(__linux__)
            if (enabled)
            {
                tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
            }
#endif
        }
    };

    void redrawPrompt(String const& prompt, String const& buffer, size_t cursor)
    {
        std::print("\r{}{}\x1b[K", prompt, buffer);
        size_t const tail = buffer.getCount() > cursor ? (buffer.getCount() - cursor) : 0;
        if (tail > 0)
        {
            std::print("\x1b[{}D", tail);
        }
        std::fflush(stdout);
    }

    static bool isWordChar(unsigned char c)
    {
        return (std::isalnum(c) != 0) || c == '_';
    }

    static size_t moveCursorWordLeft(String const& buffer, size_t cursor)
    {
        if (cursor == 0 || buffer.isEmpty())
        {
            return 0;
        }

        size_t i = cursor;
        while (i > 0 && (std::isspace(static_cast<unsigned char>(buffer[i - 1])) != 0))
        {
            --i;
        }
        while (i > 0 && !isWordChar(static_cast<unsigned char>(buffer[i - 1])) && (std::isspace(static_cast<unsigned char>(buffer[i - 1])) == 0))
        {
            --i;
        }
        while (i > 0 && isWordChar(static_cast<unsigned char>(buffer[i - 1])))
        {
            --i;
        }
        return i;
    }

    static size_t moveCursorWordRight(String const& buffer, size_t cursor)
    {
        size_t const n = buffer.getCount();
        if (cursor >= n || buffer.isEmpty())
        {
            return n;
        }

        size_t i = cursor;
        while (i < n && (std::isspace(static_cast<unsigned char>(buffer[i])) != 0))
        {
            ++i;
        }
        if (i < n && !isWordChar(static_cast<unsigned char>(buffer[i])) && (std::isspace(static_cast<unsigned char>(buffer[i])) == 0))
        {
            while (i < n && !isWordChar(static_cast<unsigned char>(buffer[i])) && (std::isspace(static_cast<unsigned char>(buffer[i])) == 0))
            {
                ++i;
            }
        }
        else
        {
            while (i < n && isWordChar(static_cast<unsigned char>(buffer[i])))
            {
                ++i;
            }
        }
        return i;
    }

    String getAppDataDir(SystemService* systemService)
    {
        if (systemService == nullptr)
        {
            return String();
        }
        return systemService->getAppDataDirectory("MosaicCLI");
    }

    static Path resolveBootPath(SystemService* systemService, String const& requested)
    {
        Path p(requested);
        // Treat non-absolute paths as app-data relative
        if (!p.isAbsolute())
        {
            String const dir = getAppDataDir(systemService);
            if (!dir.isEmpty())
            {
                return Path(dir) / requested;
            }
        }
        return p;
    }

    void loadHistoryFromDisk(SystemService* systemService, Vector<String>& history)
    {
        String const dir = getAppDataDir(systemService);
        if (dir.isEmpty())
        {
            return;
        }

        Path path = Path(dir) / "history.txt";
        std::ifstream in(path.string().stdString());
        if (!in)
        {
            return;
        }

        history.removeAll();
        std::string line;
        while (std::getline(in, line))
        {
            if (!line.empty())
            {
                history.append(line);
            }
        }
    }

    void saveHistoryToDisk(SystemService* systemService, Vector<String> const& history)
    {
        String const dir = getAppDataDir(systemService);
        if (dir.isEmpty())
        {
            return;
        }

        Path dataDir = Path(dir);
        std::error_code ec;
        FileUtilities::createDirectories(dataDir);
        Path path = dataDir / "history.txt";
        std::ofstream out(path.string().stdString(), std::ios::trunc);
        if (!out)
        {
            return;
        }
        for (auto const& h : history)
        {
            out << h << '\n';
        }
    }

    bool readLineWithHistory(String const& prompt,
                             Vector<String>& history,
                             String& out)
    {
        RawModeGuard guard;
        bool useRaw = guard.enable();

        std::string line;
        if (!useRaw)
        {
            std::print("{}", prompt);
            std::fflush(stdout);
            if (!std::getline(std::cin, line))
            {
                return false;
            }
            out = line;
            if (!out.isEmpty())
            {
                history.append(out);
            }

            return true;
        }

        String buffer;
        size_t cursor = 0;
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
                std::println("\r");
                return false;
            }
            else if (c == 127 || c == '\b')
            {
                if (cursor > 0 && !buffer.isEmpty())
                {
                    buffer.removeAt(buffer.begin() + static_cast<long>(cursor) - 1);
                    cursor--;
                    redrawPrompt(prompt, buffer, cursor);
                }
            }
            else if (c == 27)
            {
                char seq[16] = {0};
                size_t len = 0;
                if (::read(STDIN_FILENO, &seq[len], 1) <= 0)
                {
                    continue;
                }
                len++;
#if defined(__APPLE__) || defined(__linux__)
                int available = 0;
                if (ioctl(STDIN_FILENO, FIONREAD, &available) == 0)
                {
                    while (available > 0 && len < sizeof(seq))
                    {
                        ssize_t r = ::read(STDIN_FILENO, &seq[len], 1);
                        if (r <= 0)
                        {
                            break;
                        }
                        len += static_cast<size_t>(r);
                        --available;
                    }
                }
#else
                ::read(STDIN_FILENO, &seq[len], 1);
                len++;
#endif

                if (seq[0] == '[')
                {
                    char last = seq[len > 0 ? len - 1 : 0];
                    bool altModifier = false;
                    for (size_t i = 0; i + 1 < len; ++i)
                    {
                        if (seq[i] == ';' && seq[i + 1] == '3')
                        {
                            altModifier = true;
                            break;
                        }
                    }

                    if (last == 'D')
                    {
                        if (altModifier)
                        {
                            size_t const newPos = moveCursorWordLeft(buffer, cursor);
                            if (newPos != cursor)
                            {
                                cursor = newPos;
                                redrawPrompt(prompt, buffer, cursor);
                            }
                        }
                        else if (cursor > 0)
                        {
                            cursor--;
                            redrawPrompt(prompt, buffer, cursor);
                        }
                    }
                    else if (last == 'C')
                    {
                        if (altModifier)
                        {
                            size_t const newPos = moveCursorWordRight(buffer, cursor);
                            if (newPos != cursor)
                            {
                                cursor = newPos;
                                redrawPrompt(prompt, buffer, cursor);
                            }
                        }
                        else if (cursor < buffer.getCount())
                        {
                            cursor++;
                            redrawPrompt(prompt, buffer, cursor);
                        }
                    }
                    else if (last == 'A')
                    {
                        if (!history.isEmpty() && historyIndex > 0)
                        {
                            historyIndex--;
                            buffer = history[static_cast<size_t>(historyIndex)];
                            cursor = buffer.getCount();
                            redrawPrompt(prompt, buffer, cursor);
                        }
                    }
                    else if (last == 'B')
                    {
                        if (!history.isEmpty() && historyIndex < static_cast<int>(history.getCount()) - 1)
                        {
                            historyIndex++;
                            buffer = history[static_cast<size_t>(historyIndex)];
                        }
                        else
                        {
                            historyIndex = static_cast<int>(history.getCount());
                            buffer.removeAll();
                        }
                        cursor = buffer.getCount();
                        redrawPrompt(prompt, buffer, cursor);
                    }
                    else if (last == 'H' || last == '1')
                    {
                        cursor = 0;
                        redrawPrompt(prompt, buffer, cursor);
                    }
                    else if (last == 'F' || last == '4')
                    {
                        cursor = buffer.getCount();
                        redrawPrompt(prompt, buffer, cursor);
                    }
                }
                else if (seq[0] == 'O')
                {
                    char last = seq[len > 0 ? len - 1 : 0];

                    if (last == 'H')
                    {
                        cursor = 0;
                        redrawPrompt(prompt, buffer, cursor);
                    }
                    else if (last == 'F')
                    {
                        cursor = buffer.getCount();
                        redrawPrompt(prompt, buffer, cursor);
                    }
                }
                else
                {
                    if (seq[0] == 'b')
                    {
                        size_t const newPos = moveCursorWordLeft(buffer, cursor);
                        if (newPos != cursor)
                        {
                            cursor = newPos;
                            redrawPrompt(prompt, buffer, cursor);
                        }
                    }
                    else if (seq[0] == 'f')
                    {
                        size_t const newPos = moveCursorWordRight(buffer, cursor);
                        if (newPos != cursor)
                        {
                            cursor = newPos;
                            redrawPrompt(prompt, buffer, cursor);
                        }
                    }
                }
            }
            else if (c == 1)
            {
                cursor = 0;
                redrawPrompt(prompt, buffer, cursor);
            }
            else if (c == 5)
            {
                cursor = buffer.getCount();
                redrawPrompt(prompt, buffer, cursor);
            }
            else
            {
                buffer.insert(buffer.begin() + static_cast<long>(cursor), c);
                cursor++;
                redrawPrompt(prompt, buffer, cursor);
            }
        }
    }

    std::pair<String, Vector<String>> parseCommandLine(String const& input)
    {
        String trimmed = StringUtilities::trim(input);
        Vector<String> tokens;
        String currentToken;
        bool inQuotes = false;
        char quoteChar = '"';

        for (size_t i = 0; i < trimmed.getCount(); ++i)
        {
            char c = trimmed[i];
            if (!inQuotes && (c == '"' || c == '\''))
            {
                inQuotes = true;
                quoteChar = c;
            }
            else if (inQuotes && c == quoteChar)
            {
                inQuotes = false;
                if (!currentToken.isEmpty())
                {
                    tokens.append(currentToken);
                    currentToken.removeAll();
                }
            }
            else if (!inQuotes && (std::isspace(static_cast<unsigned char>(c)) != 0))
            {
                if (!currentToken.isEmpty())
                {
                    tokens.append(currentToken);
                    currentToken.removeAll();
                }
            }
            else
            {
                currentToken += c;
            }
        }

        if (!currentToken.isEmpty())
        {
            tokens.append(currentToken);
        }

        if (tokens.isEmpty())
        {
            return {"", {}};
        }

        String command = tokens[0];
        Vector<String> args(tokens.begin() + 1, tokens.end());
        return {command, args};
    }

    int runCli(int argc, char* argv[])
    {
        CliOptions options = parseArgs(argc, argv);

        ServiceContainer container;
        ServiceContext context(container);

        auto systemServicePtr = SystemService::make();
        if (systemServicePtr == nullptr)
        {
            std::println(stderr, "Failed to create SystemService");
            return 1;
        }
        container.registerServiceAs<SystemService>(std::move(systemServicePtr));
        auto systemService = MOSAIC_SERVICE(SystemService);

        setupLoggingTargets(systemService, options);

        auto settingsServicePtr = std::make_unique<SettingsService>("MosaicCLI");
        auto* settingsService = settingsServicePtr.get();
        container.registerService(std::move(settingsServicePtr));
        settingsService->load();

        auto commandServicePtr = std::make_unique<CommandService>();
        container.registerService(std::move(commandServicePtr));

        container.registerService(std::make_unique<Data::DataService>());
        if (auto* ds = MOSAIC_SERVICE(Data::DataService))
        {
            ds->initialize();
            gCliDataService = ds;
        }

        container.registerService(std::make_unique<HistoryService>());
        if (auto* hs = MOSAIC_SERVICE(HistoryService))
        {
            hs->initialize();
        }

        container.registerService(std::make_unique<ProviderService>());

        auto extensionServicePtr = std::make_unique<ExtensionService>(
            MOSAIC_SERVICE(ProviderService));
        auto* extensionService = extensionServicePtr.get();
        container.registerService(std::move(extensionServicePtr));

        if (!extensionService->initialize())
        {
            std::println(stderr, "Failed to initialize extensions");
            return 1;
        }

        extensionService->loadDeclaredStaticModules();
        extensionService->loadAllBuiltInExtensions();
        extensionService->loadEnabledExtensions();

        auto consoleService = std::make_unique<Console::ConsoleService>();
        consoleService->initialize();
        container.registerService(std::move(consoleService));

        coreModule = std::make_unique<CoreModule>();
        coreModule->initialize();

        Vector<String> history;
        loadHistoryFromDisk(systemService, history);

        gCliHistory = &history;
        gCliSystemService = systemService;
        std::signal(SIGINT, handleSignal);
        std::signal(SIGTERM, handleSignal);

        if (!options.quiet)
        {
            std::println("Mosaic CLI");
            std::println("Type 'help' for available commands.");
        }
        // Resource persistence is handled by CoreModule

        // Execute boot command file if requested
        if (options.hasBootScript)
        {
            if (!options.quiet)
            {
                std::println("Executing boot script...");
            }

            Path bootFileName = resolveBootPath(systemService, options.bootScript);
            if (auto consoleService = MOSAIC_SERVICE(Console::ConsoleService))
            {
                Console::ConsoleWriter bootWriter;
                Console::ConsoleContext bootContext(&bootWriter);
                consoleService->runScript(bootFileName.string());
                String bootOutput = bootWriter.takeString();
                if (!bootOutput.isEmpty())
                {
                    bool useColors = true;

                    if (auto settings = MOSAIC_SERVICE(SettingsService))
                    {
                        useColors = settings->tryGet<bool>("console/useColors", true);
                    }
                    if (useColors)
                    {
                        std::println("\x1b[36m{}\x1b[0m", bootOutput);
                    }
                    else
                    {
                        std::println("{}", bootOutput);
                    }
                }
            }
        }

        while (true)
        {
            String line;
#if defined(__APPLE__) || defined(__linux__)
            bool readOk = readLineWithHistory("mosaic> ", history, line);
            if (readOk == false)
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

            StringUtilities::trim(line);
            if (line.isEmpty())
            {
                continue;
            }

            saveHistoryToDisk(systemService, history);

            auto [cmd, args] = parseCommandLine(line);

            if (cmd == "exit" || cmd == "quit")
            {
                break;
            }

            if (cmd == "list")
            {
                if (auto consoleService = MOSAIC_SERVICE(Console::ConsoleService))
                {
                    auto result = consoleService->execute("commands" + String(args.isEmpty() ? "" : " " + args[0]));

                    if (!result.output.isEmpty())
                    {
                        bool useColors = true;
                        if (auto settings = MOSAIC_SERVICE(SettingsService))
                        {
                            useColors = settings->tryGet<bool>("console/useColors", true);
                        }
                        if (useColors)
                        {
                            std::println("\x1b[36m{}\x1b[0m", result.output);
                        }
                        else
                        {
                            std::println("{}", result.output);
                        }
                    }

                    if (!result.error.isEmpty())
                    {
                        bool useColors = true;
                        if (auto settings = MOSAIC_SERVICE(SettingsService))
                        {
                            useColors = settings->tryGet<bool>("console/useColors", true);
                        }
                        if (useColors)
                        {
                            std::println(stderr, "\x1b[31m{}\x1b[0m", result.error);
                        }
                        else
                        {
                            std::println(stderr, "{}", result.error);
                        }
                    }

                    auto result2 = consoleService->execute("actions" + String(args.isEmpty() ? "" : " " + args[0]));

                    if (!result2.output.isEmpty())
                    {
                        std::println("{}", result2.output);
                    }

                    if (!result2.error.isEmpty())
                    {
                        std::println(stderr, "{}", result2.error);
                    }
                }

                continue;
            }

            if (auto consoleService = MOSAIC_SERVICE(Console::ConsoleService))
            {
                auto result = consoleService->execute(line);

                if (result.output == "__CLEAR__")
                {
                    std::print("\x1b[2J\x1b[H");
                    std::fflush(stdout);
                }
                else if (result.output == "__CLEAR_HISTORY__")
                {
                    history.removeAll();
                }
                else
                {
                    if (!result.output.isEmpty())
                    {
                        bool useColors = true;
                        if (auto settings = MOSAIC_SERVICE(SettingsService))
                        {
                            useColors = settings->tryGet<bool>("console/useColors", true);
                        }
                        if (useColors)
                        {
                            std::println("\x1b[36m{}\x1b[0m", result.output);
                        }
                        else
                        {
                            std::println("{}", result.output);
                        }
                    }
                }

                if (!result.error.isEmpty())
                {
                    bool useColors = true;

                    if (auto settings = MOSAIC_SERVICE(SettingsService))
                    {
                        useColors = settings->tryGet<bool>("console/useColors", true);
                    }
                    if (useColors)
                    {
                        std::println(stderr, "\x1b[31m{}\x1b[0m", result.error);
                    }
                    else
                    {
                        std::println(stderr, "{}", result.error);
                    }
                }
            }
        }

        saveHistoryToDisk(systemService, history);

        if (auto* hs = MOSAIC_SERVICE(HistoryService))
        {
            hs->finalize();
        }

        if (auto* ext = MOSAIC_SERVICE(ExtensionService))
        {
            ext->finalize();
        }

        if (coreModule)
        {
            coreModule->finalize();
        }

        return 0;
    }

    int entryPoint(int argc, char* argv[])
    {
#if defined(NDEBUG)
        try
        {
            return runCli(argc, argv);
        }
        catch (std::exception const& e)
        {
            std::cerr << "Application error: " << e.what() << "\n";
            return 1;
        }
        catch (...)
        {
            std::cerr << "Unknown error occurred\n";
            return 1;
        }
#else
        return runCli(argc, argv);
#endif
    }
}

#if defined(MOSAIC_PLATFORM_WINDOWS)

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int)
{
    return entryPoint(__argc, __argv);
}

#else

int main(int argc, char* argv[])
{
    return Mosaic::entryPoint(argc, argv);
}

#endif
