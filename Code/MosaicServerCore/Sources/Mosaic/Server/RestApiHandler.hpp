#pragma once

#include "Mosaic/Core/Common.hpp"
#include "Mosaic/Core/HashMap.hpp"
#include "Mosaic/Core/Optional.hpp"
#include "Mosaic/Core/SortedMap.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"

namespace Mosaic::Server
{
    class MarketplaceService;
    class ServerConfig;
    class HttpServer;
    struct HttpRequest;
    struct HttpResponse;
    struct DatabaseExtension;
    struct ExtensionFilter;
    struct ExtensionRating;

    struct ApiResponse final
    {
        String status = "success"; // success, error
        String message;
        String data;                    // JSON data
        SortedMap<String, String> meta; // pagination, etc.

        static ApiResponse success(String const& data, String const& message = "");
        static ApiResponse error(String const& message, int statusCode = 400);
        static ApiResponse notFound(String const& message = "Resource not found");
        static ApiResponse unauthorized(String const& message = "Unauthorized");
        static ApiResponse serverError(String const& message = "Internal server error");

        String toJson() const;
        HttpResponse toHttpResponse(int statusCode = 200) const;
    };

    class RestApiHandler final
    {
    private:
        MarketplaceService* marketplaceService = nullptr;
        const ServerConfig* config = nullptr;
        class SqliteDatabase* database = nullptr;
        class PasswordHasher* passwordHasher = nullptr;
        HashMap<String, String> passwordResetTokens; // token -> email

    public:
        explicit RestApiHandler(MarketplaceService* service, const ServerConfig* config, class SqliteDatabase* database);

        void setPasswordHasher(class PasswordHasher* hasher)
        {
            passwordHasher = hasher;
        }

        ~RestApiHandler() = default;

        MOSAIC_NON_COPYABLE_NON_MOVABLE(RestApiHandler)

        // Route registration
        void registerRoutes(HttpServer* server);

    private:
        // Marketplace endpoints
        HttpResponse getExtensions(HttpRequest const& request);
        HttpResponse getExtension(HttpRequest const& request);
        HttpResponse getCategories(HttpRequest const& request);
        HttpResponse searchExtensions(HttpRequest const& request);

        // Publishing endpoints
        HttpResponse publishExtension(HttpRequest const& request);
        HttpResponse updateExtension(HttpRequest const& request);
        HttpResponse deleteExtension(HttpRequest const& request);

        // Download endpoints
        HttpResponse downloadExtension(HttpRequest const& request);
        HttpResponse getDownloadUrl(HttpRequest const& request);

        // Image serving endpoints
        HttpResponse serveImage(HttpRequest const& request);

        // Ratings endpoints
        HttpResponse submitRating(HttpRequest const& request);
        HttpResponse removeRating(HttpRequest const& request);
        HttpResponse getRatings(HttpRequest const& request);

        // Account endpoints
        HttpResponse getAccount(HttpRequest const& request);
        HttpResponse getAccountActivity(HttpRequest const& request);
        HttpResponse deleteAccount(HttpRequest const& request);
        HttpResponse registerAccount(HttpRequest const& request);
        HttpResponse verifyAccount(HttpRequest const& request);
        HttpResponse verifyStatus(HttpRequest const& request);
        HttpResponse loginAccount(HttpRequest const& request);
        HttpResponse changePassword(HttpRequest const& request);
        HttpResponse requestPasswordReset(HttpRequest const& request);
        HttpResponse resetPasswordWithToken(HttpRequest const& request);
        HttpResponse inspectPasswordResetToken(HttpRequest const& request);
        HttpResponse resendVerification(HttpRequest const& request);
        HttpResponse listUsers(HttpRequest const& request);
        HttpResponse getUser(HttpRequest const& request);
        HttpResponse updateUser(HttpRequest const& request);
        HttpResponse deleteUser(HttpRequest const& request);

        // Asset management (admin)
        HttpResponse listExtensionAssets(HttpRequest const& request);
        HttpResponse deleteExtensionAsset(HttpRequest const& request);
        HttpResponse uploadExtensionAsset(HttpRequest const& request);
        HttpResponse setExtensionIcon(HttpRequest const& request);
        HttpResponse resetExtensionDownloads(HttpRequest const& request);
        HttpResponse resetExtensionRatings(HttpRequest const& request);

        // Statistics endpoints
        HttpResponse getStats(HttpRequest const& request);
        HttpResponse getExtensionStats(HttpRequest const& request);

        // Health and info endpoints
        HttpResponse getHealth(HttpRequest const& request);
        HttpResponse getInfo(HttpRequest const& request);
        HttpResponse getVersion(HttpRequest const& request);

        // Helper methods
        ExtensionFilter parseFilter(HttpRequest const& request);
        String serializeExtensions(const Vector<DatabaseExtension>& extensions);
        String serializeExtension(const DatabaseExtension& extension);
        String serializeCategories(const Vector<String>& categories);
        String serializeRatings(const Vector<ExtensionRating>& ratings);

        // Pagination helpers
        SortedMap<String, String> buildPaginationMeta(const ExtensionFilter& filter, int totalCount);
        ExtensionFilter applySafeDefaults(const ExtensionFilter& filter);

        // Validation
        bool validateRequest(HttpRequest const& request);
        bool validatePublishRequest(HttpRequest const& request);
        bool validateRatingRequest(HttpRequest const& request);
        bool validateApiKey(String const& apiKey);

        // Request parsing
        String getRequestBody(HttpRequest const& request);
        SortedMap<String, String> parseJsonBody(String const& json);
        Optional<int> parseIntParam(HttpRequest const& request, String const& param, int defaultValue = 0);
        Optional<bool> parseBoolParam(HttpRequest const& request, String const& param, bool defaultValue = false);

        // Response helpers
        HttpResponse jsonResponse(const ApiResponse& response, int statusCode = 200);
        HttpResponse fileResponse(String const& filePath, String const& contentType = "");
        HttpResponse corsResponse(const HttpResponse& response, HttpRequest const& request);

        // Error handling
        HttpResponse handleError(const std::exception& e);
        HttpResponse badRequest(String const& message = "Bad request");
        HttpResponse methodNotAllowed(String const& message = "Method not allowed");
        HttpResponse tooManyRequests(String const& message = "Too many requests");

        // Security
        bool checkRateLimit(HttpRequest const& request);
        bool isAuthorized(HttpRequest const& request);
        bool isAdminRequest(HttpRequest const& request);
        String extractApiKey(HttpRequest const& request);
        String getUserHash(HttpRequest const& request);

        // Content type handling
        String getContentType(String const& filePath);
        bool isJsonRequest(HttpRequest const& request);
        bool acceptsJson(HttpRequest const& request);

        // Logging
        void logRequest(HttpRequest const& request, const HttpResponse& response);
        void logError(String const& endpoint, String const& error);
    };
}
