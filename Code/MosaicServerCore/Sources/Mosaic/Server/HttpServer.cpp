#include "Mosaic/Server/HttpServer.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Core/StringUtilities.hpp"

#include <algorithm>
#include <arpa/inet.h>
#include <cstring>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <sstream>
#include <sys/socket.h>
#include <unistd.h>

namespace Mosaic::Server
{
    String HttpRequest::getHeader(String const& name, String const& defaultValue) const
    {
        auto it = headers.find(name);
        return (it != headers.end()) ? it->second : defaultValue;
    }

    String HttpRequest::getQueryParam(String const& name, String const& defaultValue) const
    {
        auto it = queryParams.find(name);
        return (it != queryParams.end()) ? it->second : defaultValue;
    }

    String HttpRequest::getPathParam(String const& name, String const& defaultValue) const
    {
        auto it = pathParams.find(name);
        return (it != pathParams.end()) ? it->second : defaultValue;
    }

    bool HttpRequest::hasHeader(String const& name) const
    {
        return headers.find(name) != headers.end();
    }

    bool HttpRequest::hasQueryParam(String const& name) const
    {
        return queryParams.find(name) != queryParams.end();
    }

    // HttpResponse implementation
    void HttpResponse::setHeader(String const& name, String const& value)
    {
        headers[name] = value;
    }

    void HttpResponse::setJson(String const& json)
    {
        contentType = "application/json";
        body = json;
    }

    void HttpResponse::setError(int code, String const& message)
    {
        statusCode = code;
        contentType = "application/json";
        body = R"({"error": ")" + message + R"("})";
    }

    void HttpResponse::setCors(const Vector<String>& allowedOrigins)
    {
        if (allowedOrigins.isEmpty() || (allowedOrigins.getCount() == 1 && allowedOrigins[0] == "*"))
        {
            setHeader("Access-Control-Allow-Origin", "*");
        }
        else
        {
            // For now, just use the first origin. In a real implementation,
            // we'd check the Origin header against the allowed list
            setHeader("Access-Control-Allow-Origin", allowedOrigins[0]);
        }

        setHeader("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
        setHeader("Access-Control-Allow-Headers", "Content-Type, Authorization");
    }

    // Route implementation
    bool Route::matches(String const& method, String const& path) const
    {
        if (this->method != method)
            return false;

        // Split both pattern and path into segments
        Vector<String> patternSegments = splitPath(this->pattern);
        Vector<String> pathSegments = splitPath(path);

        // Must have same number of segments
        if (patternSegments.getCount() != pathSegments.getCount())
            return false;

        // Check each segment
        for (size_t i = 0; i < patternSegments.getCount(); ++i)
        {
            String const& patternSeg = patternSegments[i];
            String const& pathSeg = pathSegments[i];

            // Parameter segment (starts with {)
            if (patternSeg.startsWith("{") && patternSeg.endsWith("}"))
            {
                // Parameter matches any non-empty segment
                if (pathSeg.isEmpty())
                    return false;
                continue;
            }

            // Exact match required for non-parameter segments
            if (patternSeg != pathSeg)
                return false;
        }

        return true;
    }

    SortedMap<String, String> Route::extractParams(String const& path) const
    {
        SortedMap<String, String> parameters;

        // Split both pattern and path into segments
        Vector<String> patternSegments = splitPath(this->pattern);
        Vector<String> pathSegments = splitPath(path);

        // Extract parameters
        for (size_t i = 0; i < patternSegments.getCount() && i < pathSegments.getCount(); ++i)
        {
            String const& patternSeg = patternSegments[i];
            String const& pathSeg = pathSegments[i];

            // Parameter segment
            if (patternSeg.startsWith("{") && patternSeg.endsWith("}"))
            {
                String paramName = patternSeg.substring(1, patternSeg.getCount() - 2);
                // Percent-decode path segment
                String decoded;
                decoded.reserve(pathSeg.getCount());
                for (size_t j = 0; j < pathSeg.getCount(); ++j)
                {
                    if (pathSeg[j] == '%' && j + 2 < pathSeg.getCount())
                    {
                        int value = 0;
                        std::istringstream hexStream{std::string(pathSeg.substring(j + 1, 2))};
                        if (hexStream >> std::hex >> value)
                        {
                            decoded += static_cast<char>(value);
                            j += 2;
                        }
                        else
                        {
                            decoded += pathSeg[j];
                        }
                    }
                    else if (pathSeg[j] == '+')
                    {
                        decoded += ' ';
                    }
                    else
                    {
                        decoded += pathSeg[j];
                    }
                }
                parameters[paramName] = decoded;
            }
        }

        return parameters;
    }

    Vector<String> Route::splitPath(String const& path) const
    {
        Vector<String> segments;
        String current;

        for (char c : path)
        {
            if (c == '/')
            {
                if (!current.isEmpty())
                {
                    segments.append(current);
                    current.removeAll();
                }
            }
            else
            {
                current += c;
            }
        }

        if (!current.isEmpty())
            segments.append(current);

        return segments;
    }

    // HttpServer implementation
    HttpServer::HttpServer(String const& host, int port, int maxConnections, int threadCount)
        : host(host)
        , port(port)
        , maxConnections(maxConnections)
        , threadCount(threadCount)
    {
    }

    HttpServer::~HttpServer()
    {
        stop();
    }

    bool HttpServer::start()
    {
        if (running.load())
            return true;

        if (!createServerSocket())
        {
            MOSAIC_LOG_ERROR("HttpServer", "Failed to create server socket");
            return false;
        }

        running.store(true);

        // Start worker threads
        for (int i = 0; i < threadCount; ++i)
        {
            workerThreads.appendMake(
                [this]()
                {
                    workerLoop();
                });
        }

        // Start server thread
        serverThread = std::thread(
            [this]()
            {
                serverLoop();
            });

        MOSAIC_LOG_INFO("HttpServer", "HTTP server started on {}:{}", host, port);
        return true;
    }

    void HttpServer::stop()
    {
        if (!running.load())
            return;

        running.store(false);

        // Close server socket to unblock accept()
        closeServerSocket();

        // Wait for server thread
        if (serverThread.joinable())
        {
            serverThread.join();
        }

        // Wait for worker threads
        for (auto& worker : workerThreads)
        {
            if (worker.joinable())
            {
                worker.join();
            }
        }

        workerThreads.removeAll();

        MOSAIC_LOG_INFO("HttpServer", "HTTP server stopped");
    }

    void HttpServer::route(String const& method, String const& pattern, RouteHandler handler)
    {
        std::lock_guard<std::mutex> lock(routesMutex);
        routes.append({method, pattern, std::move(handler), {}});
    }

    void HttpServer::get(String const& pattern, RouteHandler handler)
    {
        route("GET", pattern, std::move(handler));
    }

    void HttpServer::post(String const& pattern, RouteHandler handler)
    {
        route("POST", pattern, std::move(handler));
    }

    void HttpServer::put(String const& pattern, RouteHandler handler)
    {
        route("PUT", pattern, std::move(handler));
    }

    void HttpServer::delete_(String const& pattern, RouteHandler handler)
    {
        route("DELETE", pattern, std::move(handler));
    }

    void HttpServer::options(String const& pattern, RouteHandler handler)
    {
        route("OPTIONS", pattern, std::move(handler));
    }

    void HttpServer::use(MiddlewareHandler middleware)
    {
        std::lock_guard<std::mutex> lock(middlewareMutex);
        middlewares.append(std::move(middleware));
    }

    void HttpServer::serveStatic(String const& path, String const& directory)
    {
        // TODO: Implement static file serving
        MOSAIC_LOG_WARNING("HttpServer", "Static file serving not implemented yet");
    }

    void HttpServer::serverLoop()
    {
        MOSAIC_LOG_INFO("HttpServer", "Server loop started");

        while (running.load())
        {
            // Use poll to avoid blocking indefinitely
            struct pollfd pfd;
            pfd.fd = serverSocket;
            pfd.events = POLLIN;

            int pollResult = poll(&pfd, 1, 1000); // 1 second timeout

            if (pollResult > 0 && (pfd.revents & POLLIN))
            {
                struct sockaddr_in clientAddr;
                socklen_t clientAddrLen = sizeof(clientAddr);

                int clientSocket = accept(serverSocket, (struct sockaddr*)&clientAddr, &clientAddrLen);
                if (clientSocket >= 0)
                {
                    // Handle client in a separate thread (simplified version)
                    // In a real implementation, use a thread pool
                    std::thread([this, clientSocket]()
                                {
                                    handleClient(clientSocket);
                                })
                        .detach();
                }
            }
        }

        MOSAIC_LOG_INFO("HttpServer", "Server loop ended");
    }

    void HttpServer::workerLoop()
    {
        // TODO: Implement proper worker thread pool
        while (running.load())
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
    }

    void HttpServer::handleClient(int clientSocket)
    {
        // Set socket timeout
        struct timeval timeout;
        timeout.tv_sec = 30;
        timeout.tv_usec = 0;
        setsockopt(clientSocket, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));

        try
        {
            HttpRequest request = parseHttpRequest(clientSocket, getClientAddress(clientSocket));
            HttpResponse response = handleRequest(request);

            String responseData = formatResponse(response);
            send(clientSocket, responseData.asPointer(), responseData.getCount(), 0);
        }
        catch (const std::exception& e)
        {
            MOSAIC_LOG_ERROR("HttpServer", "Error handling request: {}", e.what());
            HttpResponse errorResponse = internalErrorHandler({}, e);
            String responseData = formatResponse(errorResponse);
            send(clientSocket, responseData.asPointer(), responseData.getCount(), 0);
        }

        close(clientSocket);
    }

    HttpRequest HttpServer::parseRequest(String const& requestData, String const& remoteAddr)
    {
        HttpRequest request;
        request.remoteAddr = remoteAddr;

        std::istringstream stream{std::string(requestData)};
        std::string line;

        // Parse request line
        if (std::getline(stream, line))
        {
            std::istringstream lineStream(line);
            std::string method;
            std::string path;
            lineStream >> method >> path;
            request.method = method;

            // Split path and query
            size_t queryPos = path.find('?');
            if (queryPos != std::string::npos)
            {
                request.path = path.substr(0, queryPos);
                request.query = path.substr(queryPos + 1);
                request.queryParams = parseQueryString(request.query);
            }
            else
            {
                request.path = path;
            }
        }

        // Parse headers
        Vector<String> headerLines;
        while (std::getline(stream, line) && line != "\r")
        {
            headerLines.append(line);
        }
        request.headers = parseHeaders(headerLines);

        // Parse body
        std::ostringstream bodyStream;
        while (std::getline(stream, line))
        {
            bodyStream << line << "\n";
        }
        request.body = bodyStream.str();

        return request;
    }

    HttpRequest HttpServer::parseHttpRequest(int clientSocket, String const& remoteAddr)
    {
        HttpRequest request;
        request.remoteAddr = remoteAddr;

        // Read headers first (line by line until we hit the empty line)
        String headerData;
        String line;
        char ch;

        while (true)
        {
            // Read character by character to find complete lines
            ssize_t bytesRead = recv(clientSocket, &ch, 1, 0);
            if (bytesRead <= 0)
                break;

            if (ch == '\n')
            {
                if (!line.isEmpty() && line.back() == '\r')
                {
                    line.removeLast(); // Remove \r
                }

                if (line.isEmpty())
                {
                    // Empty line means end of headers
                    break;
                }

                headerData += line + "\n";
                line.removeAll();
            }
            else
            {
                line += ch;
            }
        }

        // Parse request line and headers
        std::istringstream stream{std::string(headerData)};
        std::string firstLine;

        if (std::getline(stream, firstLine))
        {
            std::istringstream lineStream(firstLine);
            std::string method;
            std::string path;
            lineStream >> method >> path;
            request.method = method;

            // Split path and query
            size_t queryPos = path.find('?');
            if (queryPos != std::string::npos)
            {
                request.path = path.substr(0, queryPos);
                request.query = path.substr(queryPos + 1);
                request.queryParams = parseQueryString(request.query);
            }
            else
            {
                request.path = path;
            }
        }

        // Parse headers
        Vector<String> headerLines;
        std::string headerLine;
        while (std::getline(stream, headerLine))
        {
            headerLines.append(headerLine);
        }
        request.headers = parseHeaders(headerLines);

        // Read body based on Content-Length
        auto contentLengthIt = request.headers.find("Content-Length");
        if (contentLengthIt != request.headers.end())
        {
            auto parsedLen = StringUtilities::tryParseUInt64(contentLengthIt->second);
            size_t contentLength = static_cast<size_t>(parsedLen.getValueOr(0ULL));
            if (contentLength > 0)
            {
                request.body.resize(contentLength);
                size_t totalRead = 0;

                while (totalRead < contentLength)
                {
                    ssize_t bytesRead = recv(clientSocket,
                                             static_cast<void*>(const_cast<char*>(request.body.asPointer() + totalRead)),
                                             contentLength - totalRead,
                                             0);

                    if (bytesRead <= 0)
                    {
                        MOSAIC_LOG_ERROR("HttpServer", "Failed to read request body. Expected {} bytes, got {} bytes", contentLength, totalRead);
                        break;
                    }
                    totalRead += bytesRead;
                }

                MOSAIC_LOG_DEBUG("HttpServer", "Read request body: {} bytes (expected {})", totalRead, contentLength);
            }
        }

        return request;
    }

    String HttpServer::formatResponse(const HttpResponse& response)
    {
        std::ostringstream stream;

        // Status line
        stream << "HTTP/1.1 " << response.statusCode << " " << response.statusMessage << "\r\n";

        // Headers
        stream << "Content-Type: " << response.contentType << "\r\n";
        stream << "Content-Length: " << response.body.getCount() << "\r\n";

        for (const auto& [name, value] : response.headers)
        {
            stream << name << ": " << value << "\r\n";
        }

        stream << "\r\n";
        stream << response.body;

        return stream.str();
    }

    HttpResponse HttpServer::handleRequest(HttpRequest const& request)
    {
        HttpRequest mutableRequest = request; // Make a mutable copy
        HttpResponse response;

        // Run middlewares
        if (!runMiddlewares(mutableRequest, response))
        {
            return response; // Middleware handled the request
        }

        // Find matching route
        return findRoute(mutableRequest);
    }

    HttpResponse HttpServer::findRoute(HttpRequest const& request)
    {
        std::lock_guard<std::mutex> lock(routesMutex);

        for (const auto& route : routes)
        {
            if (route.matches(request.method, request.path))
            {
                try
                {
                    // Extract path parameters and add them to the request
                    HttpRequest requestWithParams = request;
                    requestWithParams.pathParams = route.extractParams(request.path);

                    return route.handler(requestWithParams);
                }
                catch (const std::exception& e)
                {
                    return internalErrorHandler(request, e);
                }
            }
        }

        return notFoundHandler(request);
    }

    bool HttpServer::runMiddlewares(HttpRequest& request, HttpResponse& response)
    {
        std::lock_guard<std::mutex> lock(middlewareMutex);

        for (const auto& middleware : middlewares)
        {
            if (!middleware(request, response))
            {
                return false; // Middleware stopped the request
            }
        }

        return true; // Continue to route handlers
    }

    SortedMap<String, String> HttpServer::parseHeaders(const Vector<String>& headerLines)
    {
        SortedMap<String, String> headers;

        for (const auto& line : headerLines)
        {
            size_t colonPos = line.findFirstOf(':');
            if (colonPos != String::InvalidIndex)
            {
                String name = line.substring(0, colonPos);
                String value = line.substring(colonPos + 1);

                StringUtilities::trim(name);
                StringUtilities::trim(value);

                headers[name] = value;
            }
        }

        return headers;
    }

    SortedMap<String, String> HttpServer::parseQueryString(String const& query)
    {
        SortedMap<String, String> parameters;

        std::istringstream stream{std::string(query)};
        std::string pair;

        while (std::getline(stream, pair, '&'))
        {
            size_t eqPos = pair.find_first_of('=');
            if (eqPos != String::InvalidIndex)
            {
                String key = urlDecode(pair.substr(0, eqPos));
                String value = urlDecode(pair.substr(eqPos + 1));
                parameters[key] = value;
            }
        }

        return parameters;
    }

    String HttpServer::urlDecode(String const& encoded)
    {
        String decoded;
        decoded.reserve(encoded.getCount());

        for (size_t i = 0; i < encoded.getCount(); ++i)
        {
            if (encoded[i] == '%' && i + 2 < encoded.getCount())
            {
                int value;
                std::istringstream hexStream{std::string(encoded.substring(i + 1, 2))};
                if (hexStream >> std::hex >> value)
                {
                    decoded += static_cast<char>(value);
                    i += 2;
                }
                else
                {
                    decoded += encoded[i];
                }
            }
            else if (encoded[i] == '+')
            {
                decoded += ' ';
            }
            else
            {
                decoded += encoded[i];
            }
        }

        return decoded;
    }

    bool HttpServer::createServerSocket()
    {
        serverSocket = socket(AF_INET, SOCK_STREAM, 0);
        if (serverSocket < 0)
        {
            return false;
        }

        // Set socket options
        int opt = 1;
        setsockopt(serverSocket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

        // Bind socket
        struct sockaddr_in serverAddr;
        std::memset(&serverAddr, 0, sizeof(serverAddr));
        serverAddr.sin_family = AF_INET;
        serverAddr.sin_port = htons(port);

        if (host == "0.0.0.0" || host.isEmpty())
        {
            serverAddr.sin_addr.s_addr = INADDR_ANY;
        }
        else
        {
            inet_pton(AF_INET, host.asPointer(), &serverAddr.sin_addr);
        }

        if (bind(serverSocket, (struct sockaddr*)&serverAddr, sizeof(serverAddr)) < 0)
        {
            close(serverSocket);
            serverSocket = -1;
            return false;
        }

        // Listen
        if (listen(serverSocket, maxConnections) < 0)
        {
            close(serverSocket);
            serverSocket = -1;
            return false;
        }

        // If bound to port 0, retrieve the assigned port
        if (port == 0)
        {
            struct sockaddr_in assignedAddr;
            socklen_t len = sizeof(assignedAddr);
            if (getsockname(serverSocket, (struct sockaddr*)&assignedAddr, &len) == 0)
            {
                port = ntohs(assignedAddr.sin_port);
            }
        }

        return true;
    }

    void HttpServer::closeServerSocket()
    {
        if (serverSocket >= 0)
        {
            close(serverSocket);
            serverSocket = -1;
        }
    }

    String HttpServer::getClientAddress(int clientSocket)
    {
        struct sockaddr_in addr;
        socklen_t addrLen = sizeof(addr);

        if (getpeername(clientSocket, (struct sockaddr*)&addr, &addrLen) == 0)
        {
            char ip[INET_ADDRSTRLEN];
            inet_ntop(AF_INET, &addr.sin_addr, ip, INET_ADDRSTRLEN);
            return String(ip);
        }

        return "unknown";
    }

    HttpResponse HttpServer::notFoundHandler(HttpRequest const& request)
    {
        HttpResponse response;
        response.statusCode = 404;
        response.statusMessage = "Not Found";
        response.setJson(R"({"error": "Not Found"})");
        return response;
    }

    HttpResponse HttpServer::methodNotAllowedHandler(HttpRequest const& request)
    {
        HttpResponse response;
        response.statusCode = 405;
        response.statusMessage = "Method Not Allowed";
        response.setJson(R"({"error": "Method Not Allowed"})");
        return response;
    }

    HttpResponse HttpServer::internalErrorHandler(HttpRequest const& request, const std::exception& e)
    {
        HttpResponse response;
        response.statusCode = 500;
        response.statusMessage = "Internal Server Error";
        response.setJson(R"({"error": "Internal Server Error"})");
        return response;
    }
}
