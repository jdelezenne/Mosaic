#pragma once

#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"
#include "Mosaic/Server/HttpServer.hpp"
#include "Mosaic/UI/IWindowService.hpp"

#include <atomic>
#include <chrono>
#include <map>
#include <thread>

namespace Mosaic
{
    class NotificationService;
}

namespace Mosaic
{
    struct RemoteControlOptions final
    {
        int port = 0;
        int maxConnections = 0; // 0 means unlimited
    };

    class RemoteControlServer final
    {
    private:
        std::unique_ptr<Mosaic::Server::HttpServer> httpServer;
        Vector<String> allowedOrigins;
        String listenHost;
        int listenPort = 0;
        int maxConnections = 0;
        bool running = false;

        struct ClientState
        {
            bool accepted = false;
            bool pending = false;
            bool denied = false;
            std::chrono::steady_clock::time_point lastHeartbeat;
        };
        std::map<String, ClientState> clients;
        String activeClient;
        std::atomic<bool> monitorRunning{false};
        std::thread monitorThread;
        std::thread serverThread;
        int serverSocket = -1;
        std::shared_ptr<Mosaic::UI::StatusBarItem> statusBarItem;

    public:
        RemoteControlServer(String const& host, RemoteControlOptions const& options);
        ~RemoteControlServer();

        bool start();
        void stop();
        bool isRunning() const
        {
            return running;
        }
        int getPort() const
        {
            return listenPort;
        }
        String getHost() const
        {
            return listenHost;
        }

        void setAllowedOrigins(Vector<String> const& origins);

    private:
        void registerRoutes();
        Mosaic::Server::HttpResponse handleRoot(Mosaic::Server::HttpRequest const& request);
        Mosaic::Server::HttpResponse handleHandshake(Mosaic::Server::HttpRequest const& request);
        Mosaic::Server::HttpResponse handleHealth(Mosaic::Server::HttpRequest const& request);
        Mosaic::Server::HttpResponse handleHeartbeat(Mosaic::Server::HttpRequest const& request);
        Mosaic::Server::HttpResponse handleDisconnect(Mosaic::Server::HttpRequest const& request);
        Mosaic::Server::HttpResponse handleCommand(Mosaic::Server::HttpRequest const& request);
        Mosaic::Server::HttpResponse cors(Mosaic::Server::HttpResponse response) const;

        // Legacy placeholders (unused)
        void serverLoop();
        void handleClient(int clientSocket, String const& clientIp);
        String buildHttpResponse(int statusCode, String const& statusMessage, String const& contentType, String const& body, std::map<String, String> const& extraHeaders) const;
        String buildHtmlLanding() const;
        bool ensureAccepted(String const& clientIp);
        String extractClientIp(Mosaic::Server::HttpRequest const& request) const;

        void startMonitor();
        void stopMonitor();
        bool createServerSocket();
        void closeServerSocket();

        void showStatusBarConnected(String const& clientIp);
        void hideStatusBar();
        void disconnectClientByUser();
        void disconnectClientByUser(String const& clientIp);
    };
}
