#pragma once

#include "Mosaic/Core/Common.hpp"
#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/SortedMap.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"

#include <atomic>
#include <functional>
#include <mutex>
#include <thread>

namespace Mosaic::Server
{
    struct HttpRequest
    {
        String method;
        String path;
        String query;
        String body;
        SortedMap<String, String> headers;
        SortedMap<String, String> queryParams;
        SortedMap<String, String> pathParams;
        String remoteAddr;

        // Convenience methods
        String getHeader(String const& name, String const& defaultValue = "") const;
        String getQueryParam(String const& name, String const& defaultValue = "") const;
        String getPathParam(String const& name, String const& defaultValue = "") const;
        bool hasHeader(String const& name) const;
        bool hasQueryParam(String const& name) const;
    };

    struct HttpResponse
    {
        int statusCode = 200;
        String statusMessage = "OK";
        String contentType = "application/json";
        String body;
        SortedMap<String, String> headers;

        // Convenience methods
        void setHeader(String const& name, String const& value);
        void setJson(String const& json);
        void setError(int code, String const& message);
        void setCors(const Vector<String>& allowedOrigins = {"*"});
    };

    using RouteHandler = std::function<HttpResponse(const HttpRequest&)>;
    using MiddlewareHandler = std::function<bool(HttpRequest&, HttpResponse&)>;

    struct Route
    {
        String method;
        String pattern;
        RouteHandler handler;
        Vector<String> paramNames;

        bool matches(String const& method, String const& path) const;
        SortedMap<String, String> extractParams(String const& path) const;
        Vector<String> splitPath(String const& path) const;
    };

    class HttpServer
    {
    private:
        String host;
        int port;
        int maxConnections;
        int threadCount;
        std::atomic<bool> running{false};
        std::thread serverThread;
        Vector<std::thread> workerThreads;

        // Socket handling
        int serverSocket = -1;

        // Routes and middleware
        Vector<Route> routes;
        Vector<MiddlewareHandler> middlewares;
        mutable std::mutex routesMutex;
        mutable std::mutex middlewareMutex;

    public:
        HttpServer(String const& host = "127.0.0.1", int port = 8080, int maxConnections = 100, int threadCount = 4);
        ~HttpServer();

        MOSAIC_NON_COPYABLE_NON_MOVABLE(HttpServer)

        // Server lifecycle
        bool start();
        void stop();
        bool isRunning() const
        {
            return running.load();
        }

        // Route registration
        void route(String const& method, String const& pattern, RouteHandler handler);
        void get(String const& pattern, RouteHandler handler);
        void post(String const& pattern, RouteHandler handler);
        void put(String const& pattern, RouteHandler handler);
        void delete_(String const& pattern, RouteHandler handler);
        void options(String const& pattern, RouteHandler handler);

        // Middleware registration
        void use(MiddlewareHandler middleware);

        // Static file serving
        void serveStatic(String const& path, String const& directory);

        // Configuration
        void setHost(String const& host)
        {
            this->host = host;
        }
        void setPort(int port)
        {
            this->port = port;
        }
        void setMaxConnections(int maxConnections)
        {
            this->maxConnections = maxConnections;
        }
        void setThreadCount(int threadCount)
        {
            this->threadCount = threadCount;
        }

        // Status
        String getHost() const
        {
            return host;
        }
        int getPort() const
        {
            return port;
        }

    private:
        void serverLoop();
        void workerLoop();
        void handleClient(int clientSocket);

        HttpRequest parseRequest(String const& requestData, String const& remoteAddr);
        HttpRequest parseHttpRequest(int clientSocket, String const& remoteAddr);
        String formatResponse(const HttpResponse& response);
        HttpResponse handleRequest(HttpRequest const& request);
        HttpResponse findRoute(HttpRequest const& request);
        bool runMiddlewares(HttpRequest& request, HttpResponse& response);

        // HTTP parsing helpers
        SortedMap<String, String> parseHeaders(const Vector<String>& headerLines);
        SortedMap<String, String> parseQueryString(String const& query);
        String urlDecode(String const& encoded);

        // Socket helpers
        bool createServerSocket();
        void closeServerSocket();
        String getClientAddress(int clientSocket);

        // Default handlers
        HttpResponse notFoundHandler(HttpRequest const& request);
        HttpResponse methodNotAllowedHandler(HttpRequest const& request);
        HttpResponse internalErrorHandler(HttpRequest const& request, const std::exception& e);
    };
}
