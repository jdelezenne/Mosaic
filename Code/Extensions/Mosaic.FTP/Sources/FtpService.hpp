#pragma once

#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Network/TcpSocket.hpp"

#include "Mosaic/Core/Foundation.hpp"

#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>

namespace Mosaic
{
    class FtpService
    {
    private:
        Network::TcpSocket socket;
        String lastResponse;
        String serverHost;
        std::thread controlThread;
        std::atomic<bool> stopReader{false};
        std::atomic<bool> readerRunning{false};
        std::mutex replyMutex;
        std::condition_variable replyCv;
        std::deque<String> replyQueue;
        std::mutex logMutex;
        Vector<String> logLines;
        bool featuresProbed = false;
        bool featureHasMlsd = false;
        bool preferMlsd = true;
        bool skipFeatProbe = false;
        std::atomic<bool> cancelRequested{false};

    public:
        FtpService() = default;
        ~FtpService();

        bool connect(String const& host, int port = 21, int timeoutSeconds = 10);
        void disconnect();
        bool isConnected() const;

        // Basic commands
        bool login(String const& username, String const& password);
        bool sendRaw(String const& command);
        String receiveLine(int timeoutSeconds = 10);

        bool enterPassive(String& dataHost, int& dataPort);
        Vector<String> list(String const& path);

        struct FtpEntry
        {
            String name;
            String date;
            uint64_t size = 0;
            bool isDirectory = false;
        };

        Vector<FtpEntry> listEntries(String const& path);
        bool cwd(String const& path);
        String pwd();

        bool waitForReplyPrefix(std::initializer_list<char const*> prefixes, String& line, int timeoutSeconds);
        Vector<String> copyLog();
        void clearLog();

        String const& getLastResponse() const
        {
            return lastResponse;
        }
        void setPreferMlsd(bool v)
        {
            preferMlsd = v;
        }
        void setSkipFeatProbe(bool v)
        {
            skipFeatProbe = v;
        }
        void requestCancel()
        {
            cancelRequested = true;
        }
        void clearCancel()
        {
            cancelRequested = false;
        }

    private:
        bool readGreeting();
        void startReader();
        void stopReaderThread();
        void controlLoop();
        void pushReply(String const& line);
        void writeLog(String const& line);
    };
}
