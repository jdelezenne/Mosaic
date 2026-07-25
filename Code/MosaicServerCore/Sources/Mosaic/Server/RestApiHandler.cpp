#include "Mosaic/Server/RestApiHandler.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Network/SmtpClient.hpp"
#include "Mosaic/Server/HttpServer.hpp"
#include "Mosaic/Server/MarketplaceService.hpp"
#include "Mosaic/Server/PackageManager.hpp"
#include "Mosaic/Server/ServerConfig.hpp"
#include "Mosaic/Server/SqliteDatabase.hpp"

#include <algorithm>
#include <ctime>
#include <filesystem>
#include <fstream>

#include <nlohmann/json.hpp>

namespace Mosaic::Server
{
    HttpResponse RestApiHandler::listExtensionAssets(HttpRequest const& request)
    {
        try
        {
            String id = request.getPathParam("id");
            if (id.isEmpty())
                return badRequest("Missing id");
            String key = request.getHeader("X-User-Key", request.getQueryParam("userKey"));
            auto me = database ? database->getUserByEmail(key) : Optional<UserAccount>{};
            if (!me || !me->verified || !me->isAdmin)
                return ApiResponse::unauthorized().toHttpResponse(401);
            auto names = database->getExtensionAssetNames(id);
            nlohmann::json res;
            res["assets"] = names;
            return corsResponse(ApiResponse::success(res.dump()).toHttpResponse(), request);
        }
        catch (const std::exception& e)
        {
            return handleError(e);
        }
    }

    HttpResponse RestApiHandler::deleteExtensionAsset(HttpRequest const& request)
    {
        try
        {
            String id = request.getPathParam("id");
            String name = request.getPathParam("name");
            if (id.isEmpty() || name.isEmpty())
                return badRequest("Missing params");
            String key = request.getHeader("X-User-Key", request.getQueryParam("userKey"));
            auto me = database ? database->getUserByEmail(key) : Optional<UserAccount>{};
            if (!me || !me->verified || !me->isAdmin)
                return ApiResponse::unauthorized().toHttpResponse(401);
            // delete from DB
            if (!database->deleteExtensionAsset(id, name))
                return ApiResponse::serverError("Failed to delete asset").toHttpResponse(500);
            // if was icon, clear icon
            auto ext = database->getExtension(id);
            if (ext.hasValue())
            {
                if (ext->icon == name)
                {
                    database->setExtensionIcon(id, "");
                }
            }
            // delete file on disk
            String assetsPath = config ? config->getResolvedAssetsPath() : "./server-data/assets";
            String path = assetsPath + "/images/" + id + "/" + name;

            FileUtilities::remove(path);

            nlohmann::json res;
            res["deleted"] = true;
            res["name"] = name;
            return corsResponse(ApiResponse::success(res.dump()).toHttpResponse(), request);
        }
        catch (const std::exception& e)
        {
            return handleError(e);
        }
    }

    HttpResponse RestApiHandler::uploadExtensionAsset(HttpRequest const& request)
    {
        try
        {
            String id = request.getPathParam("id");
            if (id.isEmpty())
                return badRequest("Missing id");
            String key = request.getHeader("X-User-Key", request.getQueryParam("userKey"));
            auto me = database ? database->getUserByEmail(key) : Optional<UserAccount>{};
            if (!me || !me->verified || !me->isAdmin)
                return ApiResponse::unauthorized().toHttpResponse(401);
            if (request.body.isEmpty())
                return badRequest("Missing file body");
            // Save file to assets/images/{id}/{sanitizedOriginalOrUnique}

            String assetsPath = config ? config->getResolvedAssetsPath() : "./server-data/assets";
            FileUtilities::createDirectories(assetsPath + "/images/" + id);
            // Determine filename from header (X-Filename) and sanitize
            auto sanitize = [](String s)
            {
                // strip any path
                size_t p = s.findLastOf("/\\");
                if (p != String::InvalidIndex && p + 1 < s.getCount())
                    s = s.substring(p + 1);
                if (s.isEmpty())
                    s = "upload.bin";
                for (char& c : s)
                {
                    if (!std::isalnum((unsigned char)c) && c != '.' && c != '-' && c != '_')
                        c = '_';
                }
                if (s.findFirstOf('.') == String::InvalidIndex)
                    s += ".bin";
                return s;
            };
            String base = sanitize(request.getHeader("X-Filename"));
            // Ensure uniqueness (avoid overwrite)
            String dir = assetsPath + "/images/" + id + "/";
            String name = base;
            auto splitExt = [](String const& s)
            {
                size_t p = s.findLastOf('.');
                if (p == String::InvalidIndex)
                    return std::pair<String, String>{s, ""};
                return std::pair<String, String>{s.substring(0, p), s.substring(p)};
            };
            auto [stem, ext] = splitExt(base);
            int counter = 1;
            while (FileUtilities::exists(dir + name))
            {
                name = stem + "-" + StringUtilities::toString(counter++) + ext;
            }

            String path = dir + name;
            std::ofstream out(std::string(path), std::ios::binary);
            if (!out.is_open())
                return ApiResponse::serverError("Failed to save file").toHttpResponse(500);
            out.write(request.body.asPointer(), request.body.getCount());
            out.close();
            if (!database->insertExtensionAsset(id, name))
                return ApiResponse::serverError("Failed to register asset").toHttpResponse(500);
            nlohmann::json res;
            res["name"] = name;
            return corsResponse(ApiResponse::success(res.dump()).toHttpResponse(), request);
        }
        catch (const std::exception& e)
        {
            return handleError(e);
        }
    }

    HttpResponse RestApiHandler::setExtensionIcon(HttpRequest const& request)
    {
        try
        {
            String id = request.getPathParam("id");
            if (id.isEmpty())
                return badRequest("Missing id");
            String key = request.getHeader("X-User-Key", request.getQueryParam("userKey"));
            auto me = database ? database->getUserByEmail(key) : Optional<UserAccount>{};
            if (!me || !me->verified || !me->isAdmin)
                return ApiResponse::unauthorized().toHttpResponse(401);
            nlohmann::json body;
            try
            {
                body = nlohmann::json::parse(request.body);
            }
            catch (...)
            {
                return badRequest("Invalid JSON");
            }

            String icon = body.value("icon", "");
            // Normalize: store only filename if a path was provided
            if (!icon.isEmpty())
            {
                size_t pos = icon.findLastOf('/');
                if (pos != String::InvalidIndex && pos + 1 < icon.getCount())
                    icon = icon.substring(pos + 1);
            }

            if (!database->setExtensionIcon(id, icon))
                return ApiResponse::serverError("Failed to set icon").toHttpResponse(500);
            nlohmann::json res;
            res["icon"] = icon;
            return corsResponse(ApiResponse::success(res.dump()).toHttpResponse(), request);
        }
        catch (const std::exception& e)
        {
            return handleError(e);
        }
    }

    HttpResponse RestApiHandler::resetExtensionDownloads(HttpRequest const& request)
    {
        try
        {
            String id = request.getPathParam("id");
            if (id.isEmpty())
                return badRequest("Missing id");
            String key = request.getHeader("X-User-Key", request.getQueryParam("userKey"));
            auto me = database ? database->getUserByEmail(key) : Optional<UserAccount>{};
            if (!me || !me->verified || !me->isAdmin)
                return ApiResponse::unauthorized().toHttpResponse(401);
            if (!database->resetExtensionDownloads(id))
                return ApiResponse::serverError("Failed to reset downloads").toHttpResponse(500);
            nlohmann::json res;
            res["reset"] = "downloads";
            res["id"] = id;
            return corsResponse(ApiResponse::success(res.dump()).toHttpResponse(), request);
        }
        catch (const std::exception& e)
        {
            return handleError(e);
        }
    }

    HttpResponse RestApiHandler::resetExtensionRatings(HttpRequest const& request)
    {
        try
        {
            String id = request.getPathParam("id");
            if (id.isEmpty())
                return badRequest("Missing id");
            String key = request.getHeader("X-User-Key", request.getQueryParam("userKey"));
            auto me = database ? database->getUserByEmail(key) : Optional<UserAccount>{};
            if (!me || !me->verified || !me->isAdmin)
                return ApiResponse::unauthorized().toHttpResponse(401);
            if (!database->resetExtensionRatings(id))
                return ApiResponse::serverError("Failed to reset ratings").toHttpResponse(500);
            nlohmann::json res;
            res["reset"] = "ratings";
            res["id"] = id;
            return corsResponse(ApiResponse::success(res.dump()).toHttpResponse(), request);
        }
        catch (const std::exception& e)
        {
            return handleError(e);
        }
    }

    // ApiResponse implementation
    ApiResponse ApiResponse::success(String const& data, String const& message)
    {
        ApiResponse response;
        response.status = "success";
        response.data = data;
        response.message = message;
        return response;
    }

    ApiResponse ApiResponse::error(String const& message, int statusCode)
    {
        ApiResponse response;
        response.status = "error";
        response.message = message;
        return response;
    }

    ApiResponse ApiResponse::notFound(String const& message)
    {
        return error(message.isEmpty() ? "Resource not found" : message);
    }

    ApiResponse ApiResponse::unauthorized(String const& message)
    {
        return error(message.isEmpty() ? "Unauthorized" : message);
    }

    ApiResponse ApiResponse::serverError(String const& message)
    {
        return error(message.isEmpty() ? "Internal server error" : message);
    }

    String ApiResponse::toJson() const
    {
        nlohmann::json json;
        json["status"] = status;
        json["message"] = message;

        if (!data.isEmpty())
        {
            // Try to parse data as JSON, otherwise treat as string
            try
            {
                json["data"] = nlohmann::json::parse(data);
            }
            catch (...)
            {
                json["data"] = data;
            }
        }

        if (!meta.isEmpty())
        {
            nlohmann::json metaJson;

            for (const auto& [key, value] : meta)
            {
                metaJson[key.asPointer()] = value.asPointer();
            }
            json["meta"] = metaJson;
        }

        return json.dump();
    }

    HttpResponse ApiResponse::toHttpResponse(int statusCode) const
    {
        HttpResponse response;
        response.statusCode = statusCode;
        response.setJson(toJson());
        return response;
    }

    // RestApiHandler implementation
    RestApiHandler::RestApiHandler(MarketplaceService* service, const ServerConfig* config, SqliteDatabase* database)
        : marketplaceService(service)
        , config(config)
        , database(database)
    {
    }

    void RestApiHandler::registerRoutes(HttpServer* server)
    {
        if (!server)
            return;

        // Extensions endpoints
        server->get("/api/v1/extensions", [this](const HttpRequest& req)
                    {
                        return getExtensions(req);
                    });
        server->get("/api/v1/extensions/{id}", [this](const HttpRequest& req)
                    {
                        return getExtension(req);
                    });
        server->get("/api/v1/extensions/{id}/download/{platform}", [this](const HttpRequest& req)
                    {
                        return downloadExtension(req);
                    });

        // Categories and search
        server->get("/api/v1/categories", [this](const HttpRequest& req)
                    {
                        return getCategories(req);
                    });
        server->get("/api/v1/search", [this](const HttpRequest& req)
                    {
                        return searchExtensions(req);
                    });
        server->get("/api/v1/search/{query}", [this](const HttpRequest& req)
                    {
                        return searchExtensions(req);
                    });

        // Featured/trending/recent removed

        // Publishing endpoints
        server->post("/api/v1/extensions", [this](const HttpRequest& req)
                     {
                         return publishExtension(req);
                     });
        server->put("/api/v1/extensions/{id}", [this](const HttpRequest& req)
                    {
                        return updateExtension(req);
                    });
        server->delete_("/api/v1/extensions/{id}", [this](const HttpRequest& req)
                        {
                            return deleteExtension(req);
                        });

        // Ratings endpoints
        server->post("/api/v1/extensions/{id}/rating", [this](const HttpRequest& req)
                     {
                         return submitRating(req);
                     });
        server->delete_("/api/v1/extensions/{id}/rating", [this](const HttpRequest& req)
                        {
                            return removeRating(req);
                        });

        // Account endpoints
        server->get("/api/v1/account", [this](const HttpRequest& req)
                    {
                        return getAccount(req);
                    });
        server->delete_("/api/v1/account", [this](const HttpRequest& req)
                        {
                            return deleteAccount(req);
                        });
        server->get("/api/v1/extensions/{id}/ratings", [this](const HttpRequest& req)
                    {
                        return getRatings(req);
                    });
        // Admin assets
        server->get("/api/v1/extensions/{id}/assets", [this](const HttpRequest& req)
                    {
                        return listExtensionAssets(req);
                    });
        server->delete_("/api/v1/extensions/{id}/assets/{name}", [this](const HttpRequest& req)
                        {
                            return deleteExtensionAsset(req);
                        });
        server->post("/api/v1/extensions/{id}/assets", [this](const HttpRequest& req)
                     {
                         return uploadExtensionAsset(req);
                     });
        server->post("/api/v1/extensions/{id}/icon", [this](const HttpRequest& req)
                     {
                         return setExtensionIcon(req);
                     });
        server->post("/api/v1/extensions/{id}/reset/downloads", [this](const HttpRequest& req)
                     {
                         return resetExtensionDownloads(req);
                     });
        server->post("/api/v1/extensions/{id}/reset/ratings", [this](const HttpRequest& req)
                     {
                         return resetExtensionRatings(req);
                     });

        // Statistics endpoints
        server->get("/api/v1/stats", [this](const HttpRequest& req)
                    {
                        return getStats(req);
                    });
        server->get("/api/v1/extensions/{id}/stats", [this](const HttpRequest& req)
                    {
                        return getExtensionStats(req);
                    });

        // Image serving endpoints
        server->get("/api/v1/images/{extensionId}/{filename}", [this](const HttpRequest& req)
                    {
                        return serveImage(req);
                    });

        // Health and info endpoints
        server->get("/api/v1/health", [this](const HttpRequest& req)
                    {
                        return getHealth(req);
                    });
        server->get("/api/v1/info", [this](const HttpRequest& req)
                    {
                        return getInfo(req);
                    });
        server->get("/api/v1/version", [this](const HttpRequest& req)
                    {
                        return getVersion(req);
                    });

        // Account registration and verification
        server->post("/api/v1/account/register", [this](const HttpRequest& req)
                     {
                         return registerAccount(req);
                     });
        server->post("/api/v1/account/verify/resend", [this](const HttpRequest& req)
                     {
                         return resendVerification(req);
                     });
        server->get("/api/v1/account/verify", [this](const HttpRequest& req)
                    {
                        return verifyAccount(req);
                    });
        server->get("/api/v1/account/verify/status", [this](const HttpRequest& req)
                    {
                        return verifyStatus(req);
                    });
        server->get("/api/v1/account/activity", [this](const HttpRequest& req)
                    {
                        return getAccountActivity(req);
                    });
        server->post("/api/v1/account/login", [this](const HttpRequest& req)
                     {
                         return loginAccount(req);
                     });
        server->post("/api/v1/account/password", [this](const HttpRequest& req)
                     {
                         return changePassword(req);
                     });
        server->post("/api/v1/account/password/reset/request", [this](const HttpRequest& req)
                     {
                         return requestPasswordReset(req);
                     });
        server->post("/api/v1/account/password/reset", [this](const HttpRequest& req)
                     {
                         return resetPasswordWithToken(req);
                     });
        server->get("/api/v1/account/password/reset/inspect", [this](const HttpRequest& req)
                    {
                        return inspectPasswordResetToken(req);
                    });
        // Admin user management (no auth in simplified schema)
        server->get("/api/v1/admin/users", [this](const HttpRequest& req)
                    {
                        return listUsers(req);
                    });
        server->get("/api/v1/admin/users/{email}", [this](const HttpRequest& req)
                    {
                        return getUser(req);
                    });
        server->put("/api/v1/admin/users/{email}", [this](const HttpRequest& req)
                    {
                        return updateUser(req);
                    });
        server->delete_("/api/v1/admin/users/{email}", [this](const HttpRequest& req)
                        {
                            return deleteUser(req);
                        });

        // CORS preflight
        server->options("/api/v1/*", [this](const HttpRequest& req) -> HttpResponse
                        {
                            HttpResponse response;
                            response.statusCode = 200;
                            response.body = "";
                            response.setCors();
                            return response;
                        });

        MOSAIC_LOG_INFO("RestApiHandler", "API routes registered");
    }

    HttpResponse RestApiHandler::getExtensions(HttpRequest const& request)
    {
        try
        {
            if (!marketplaceService)
            {
                return ApiResponse::serverError("Marketplace service not available").toHttpResponse(500);
            }

            ExtensionFilter filter = parseFilter(request);
            auto extensions = marketplaceService->getExtensions(filter);

            String data = serializeExtensions(extensions);
            auto meta = buildPaginationMeta(filter, static_cast<int>(extensions.getCount()));

            ApiResponse response = ApiResponse::success(data);
            response.meta = meta;

            return corsResponse(response.toHttpResponse(), request);
        }
        catch (const std::exception& e)
        {
            return handleError(e);
        }
    }

    HttpResponse RestApiHandler::getExtension(HttpRequest const& request)
    {
        try
        {
            if (!marketplaceService)
            {
                return ApiResponse::serverError("Marketplace service not available").toHttpResponse(500);
            }

            String id = request.getPathParam("id");
            if (id.isEmpty())
            {
                return badRequest("Extension ID is required");
            }

            auto extension = marketplaceService->getExtension(id);
            if (!extension)
            {
                return ApiResponse::notFound("Extension not found").toHttpResponse(404);
            }

            String data = serializeExtension(*extension);
            return corsResponse(ApiResponse::success(data).toHttpResponse(), request);
        }
        catch (const std::exception& e)
        {
            return handleError(e);
        }
    }

    HttpResponse RestApiHandler::getCategories(HttpRequest const& request)
    {
        try
        {
            if (!marketplaceService)
            {
                return ApiResponse::serverError("Marketplace service not available").toHttpResponse(500);
            }

            auto categories = marketplaceService->getCategories();
            String data = serializeCategories(categories);

            return corsResponse(ApiResponse::success(data).toHttpResponse(), request);
        }
        catch (const std::exception& e)
        {
            return handleError(e);
        }
    }

    HttpResponse RestApiHandler::searchExtensions(HttpRequest const& request)
    {
        try
        {
            if (!marketplaceService)
            {
                return ApiResponse::serverError("Marketplace service not available").toHttpResponse(500);
            }

            // Support both query param (?q=) and path param (/search/{query})
            String query = request.getQueryParam("q");
            if (query.isEmpty())
            {
                query = request.getPathParam("query");
            }

            if (query.isEmpty())
            {
                return badRequest("Search query is required");
            }

            ExtensionFilter filter = parseFilter(request);
            auto extensions = marketplaceService->searchExtensions(query, filter);

            String data = serializeExtensions(extensions);
            auto meta = buildPaginationMeta(filter, static_cast<int>(extensions.getCount()));

            ApiResponse response = ApiResponse::success(data);
            response.meta = meta;

            return corsResponse(response.toHttpResponse(), request);
        }
        catch (const std::exception& e)
        {
            return handleError(e);
        }
    }

    // Removed handlers for featured/trending/recent

    HttpResponse RestApiHandler::publishExtension(HttpRequest const& request)
    {
        try
        {
            if (!validatePublishRequest(request))
            {
                return badRequest("Invalid publish request");
            }

            // Extract publisher ID from headers or query parameters
            String publisherId = request.getHeader("X-API-Key", request.getQueryParam("apiKey", "anonymous"));

            // Check if we have a request body with file data
            if (request.body.isEmpty())
            {
                return badRequest("No file data provided. Please upload a .mosaicpkg extension package.");
            }

            // Create temporary file to store uploaded package using configured temp path
            String tempDir = config ? config->getResolvedTempPath() : "./server-data/temp";
            FileUtilities::createDirectories(tempDir);
            String tempFile = tempDir + "/" + StringUtilities::toString(std::time(nullptr)) + "_extension.mosaicpkg";

            // Write uploaded data to temporary file
            std::ofstream file(std::string(tempFile), std::ios::binary);
            if (!file.is_open())
            {
                return ApiResponse::serverError("Failed to create temporary file").toHttpResponse(500);
            }

            file.write(request.body.asPointer(), request.body.getCount());
            file.close();

            // Create publish request
            PublishRequest publishRequest;
            publishRequest.packagePath = tempFile;
            publishRequest.publisherId = publisherId;
            publishRequest.forcUpdate = request.getQueryParam("force", "false") == "true";

            // Call marketplace service to publish extension
            PublishResult result = marketplaceService->publishExtension(publishRequest);

            // Clean up temporary file
            FileUtilities::remove(tempFile);

            // Return result
            if (result.success)
            {
                nlohmann::json response;
                response["extensionId"] = result.extensionId;
                response["message"] = result.message.isEmpty() ? "Extension published successfully" : result.message;
                if (!result.warnings.isEmpty())
                {
                    response["warnings"] = result.warnings;
                }

                return ApiResponse::success(response.dump(), "Extension published successfully").toHttpResponse(201);
            }
            else
            {
                nlohmann::json errorResponse;
                errorResponse["message"] = result.message.isEmpty() ? "Failed to publish extension" : result.message;
                if (!result.errors.isEmpty())
                {
                    errorResponse["errors"] = result.errors;
                }

                return ApiResponse::error(errorResponse.dump()).toHttpResponse(400);
            }
        }
        catch (const std::exception& e)
        {
            return handleError(e);
        }
    }

    HttpResponse RestApiHandler::updateExtension(HttpRequest const& request)
    {
        try
        {
            // Admin-only
            String key = request.getHeader("X-User-Key", request.getQueryParam("userKey"));
            if (key.isEmpty())
                return ApiResponse::unauthorized("Unauthorized").toHttpResponse(401);
            auto me = database ? database->getUserByEmail(key) : Optional<UserAccount>{};
            if (!me || !me->verified || !me->isAdmin)
                return ApiResponse::unauthorized("Unauthorized").toHttpResponse(401);

            if (!database)
                return ApiResponse::serverError("Database not available").toHttpResponse(500);

            String id = request.getPathParam("id");
            if (id.isEmpty())
                return badRequest("Extension ID is required");

            auto existing = database->getExtension(id);
            if (!existing)
                return ApiResponse::notFound("Extension not found").toHttpResponse(404);

            nlohmann::json body;
            try
            {
                body = nlohmann::json::parse(request.body);
            }
            catch (...)
            {
                return badRequest("Invalid JSON");
            }

            DatabaseExtension ext = *existing;
            if (body.contains("name") && body["name"].is_string())
                ext.name = body["name"].get<String>();
            if (body.contains("title") && body["title"].is_string())
                ext.title = body["title"].get<String>();
            if (body.contains("version") && body["version"].is_string())
                ext.version = body["version"].get<String>();
            if (body.contains("description") && body["description"].is_string())
                ext.description = body["description"].get<String>();
            if (body.contains("author") && body["author"].is_string())
                ext.author = body["author"].get<String>();
            if (body.contains("icon") && body["icon"].is_string())
                ext.icon = body["icon"].get<String>();

            if (body.contains("categories") && body["categories"].is_array())
            {
                ext.categories.removeAll();
                for (auto const& v : body["categories"])
                    if (v.is_string())
                        ext.categories.append(v.get<String>());
            }

            if (body.contains("platforms") && body["platforms"].is_array())
            {
                ext.platforms.removeAll();
                for (auto const& v : body["platforms"])
                    if (v.is_string())
                        ext.platforms.append(v.get<String>());
            }

            if (body.contains("tags") && body["tags"].is_array())
            {
                ext.tags.removeAll();
                for (auto const& v : body["tags"])
                    if (v.is_string())
                        ext.tags.append(v.get<String>());
            }

            if (body.contains("images") && body["images"].is_array())
            {
                ext.images.removeAll();
                for (auto const& v : body["images"])
                    if (v.is_string())
                        ext.images.append(v.get<String>());
            }

            if (!database->updateExtension(ext))
                return ApiResponse::serverError("Failed to update extension").toHttpResponse(500);

            // Rebuild package to reflect updated metadata (manifest/icon/images)
            if (marketplaceService)
            {
                if (auto* pkg = marketplaceService->getPackageManager())
                {
                    try
                    {
                        String original = pkg->generatePackagePath(id, ext.version);
                        if (!original.isEmpty() && FileUtilities::exists(original))
                        {
                            // Extract original contents to a temp dir
                            String baseTemp = config ? config->getResolvedTempPath() : String("./server-data/temp");
                            FileUtilities::createDirectories(baseTemp);
                            String extractDir = baseTemp + "/repack_" + StringUtilities::toString(std::time(nullptr));

                            if (pkg->extractZipFile(original, extractDir))
                            {
                                // Write updated marketplace.json with DB fields
                                nlohmann::json mkt;
                                mkt["name"] = ext.id.isEmpty() ? ext.name : ext.id;
                                mkt["title"] = ext.title;
                                mkt["version"] = ext.version;
                                mkt["description"] = ext.description;
                                mkt["author"] = ext.author;
                                mkt["categories"] = ext.categories;
                                if (!ext.tags.isEmpty())
                                    mkt["tags"] = ext.tags;
                                if (!ext.images.isEmpty())
                                    mkt["images"] = ext.images;
                                if (!ext.icon.isEmpty())
                                    mkt["icon"] = ext.icon;
                                try
                                {
                                    std::ofstream mf{std::string((extractDir + "/marketplace.json"))};
                                    mf << mkt.dump(2);
                                }
                                catch (...)
                                {
                                }

                                // Also patch extension.json minimum fields to mirror updated metadata
                                try
                                {
                                    String extPath = extractDir + "/extension.json";
                                    std::ifstream ef{std::string(extPath)};
                                    String ec((std::istreambuf_iterator<char>(ef)), std::istreambuf_iterator<char>());
                                    ef.close();
                                    if (!ec.isEmpty())
                                    {
                                        nlohmann::json ej = nlohmann::json::parse(ec);
                                        ej["name"] = mkt.value("name", ext.name);
                                        ej["author"] = ext.author;
                                        ej["version"] = ext.version;
                                        ej["categories"] = ext.categories;
                                        if (!ext.description.isEmpty())
                                            ej["description"] = ext.description;
                                        if (!ext.icon.isEmpty())
                                        {
                                            String iconBase = ext.icon;
                                            size_t p = iconBase.findLastOf('/');
                                            if (p != String::InvalidIndex && p + 1 < iconBase.getCount())
                                                iconBase = iconBase.substring(p + 1);
                                            ej["icon"] = iconBase;
                                        }
                                        std::ofstream eo{std::string(extPath)};
                                        eo << ej.dump(2);
                                    }
                                }
                                catch (...)
                                {
                                }

                                // Collect top-level entries and rebuild package preserving all content
                                Vector<String> inputs;
                                for (auto const& p : FileUtilities::listEntries(Path(extractDir), true, true))
                                {
                                    inputs.append(p.string());
                                }
                                String tmpZip = baseTemp + "/repack_pkg_" + StringUtilities::toString(std::time(nullptr)) + ".mosaicpkg";
                                if (!inputs.isEmpty() && pkg->createZipFile(tmpZip, inputs))
                                {
                                    FileUtilities::copyFile(tmpZip, original, true);
                                    FileUtilities::remove(tmpZip);
                                }
                                // Cleanup
                                pkg->deleteDirectory(extractDir);
                            }
                        }
                    }
                    catch (...)
                    {
                    }
                }
            }

            String data = serializeExtension(ext);
            return corsResponse(ApiResponse::success(data).toHttpResponse(), request);
        }
        catch (const std::exception& e)
        {
            return handleError(e);
        }
    }

    HttpResponse RestApiHandler::deleteExtension(HttpRequest const& request)
    {
        try
        {
            if (!marketplaceService)
            {
                return ApiResponse::serverError("Marketplace service not available").toHttpResponse(500);
            }

            // Extract extension ID from path
            String id = request.getPathParam("id");
            if (id.isEmpty())
            {
                return badRequest("Extension ID is required");
            }

            // Optional: API key for authorization (fallback to remote address)
            String apiKey = request.getHeader("X-API-Key", request.getQueryParam("apiKey"));
            String publisherId = !apiKey.isEmpty() ? apiKey : getUserHash(request);

            bool success = marketplaceService->deleteExtension(id, publisherId);
            if (success)
            {
                nlohmann::json response;
                response["message"] = "Extension deleted";
                response["id"] = id;
                return corsResponse(ApiResponse::success(response.dump()).toHttpResponse(), request);
            }
            else
            {
                return ApiResponse::error("Failed to delete extension").toHttpResponse(400);
            }
        }
        catch (const std::exception& e)
        {
            return handleError(e);
        }
    }

    HttpResponse RestApiHandler::downloadExtension(HttpRequest const& request)
    {
        try
        {
            String id = request.getPathParam("id");
            String platform = request.getPathParam("platform");

            if (id.isEmpty() || platform.isEmpty())
            {
                return badRequest("Extension ID and platform are required");
            }

            if (!marketplaceService)
            {
                return ApiResponse::serverError("Marketplace service not available").toHttpResponse(500);
            }

            // Get extension info to find version and validate existence
            auto extension = marketplaceService->getExtension(id);
            if (!extension)
            {
                return ApiResponse::notFound("Extension not found").toHttpResponse(404);
            }

            // Get PackageManager to build the proper package path
            auto* packageManager = marketplaceService->getPackageManager();
            if (!packageManager)
            {
                MOSAIC_LOG_ERROR("RestApiHandler", "PackageManager not available");
                return ApiResponse::serverError("Package manager not available").toHttpResponse(500);
            }

            // Use PackageManager's method to get the correct package path
            String originalPackagePath = packageManager->generatePackagePath(id, extension->version);

            MOSAIC_LOG_DEBUG("RestApiHandler", "Extension info: id={}, version={}", id, extension->version);
            MOSAIC_LOG_DEBUG("RestApiHandler", "Generated package path: {}", originalPackagePath);
            MOSAIC_LOG_DEBUG("RestApiHandler", "Looking for original package file: {}", originalPackagePath);

            // Check if original package exists
            if (!FileUtilities::exists(originalPackagePath))
            {
                MOSAIC_LOG_ERROR("RestApiHandler", "Original package file not found: {}", originalPackagePath);

                // List available files for debugging
                String packageDir = Path(originalPackagePath).parentPath().string();
                if (FileUtilities::exists(packageDir))
                {
                    MOSAIC_LOG_ERROR("RestApiHandler", "Available files in {}: ", packageDir);

                    for (auto const& p : FileUtilities::listEntries(Path(packageDir), true, true))
                    {
                        MOSAIC_LOG_ERROR("RestApiHandler", "  - {}", p.filename());
                    }
                }
                else
                {
                    MOSAIC_LOG_ERROR("RestApiHandler", "Package directory does not exist: {}", packageDir);
                }

                return ApiResponse::notFound("Package file not found").toHttpResponse(404);
            }

            // Serve the original stored package (.mosaicpkg)
            auto originalFileSize = FileUtilities::fileSize(originalPackagePath);
            MOSAIC_LOG_DEBUG("RestApiHandler", "Serving original package: {} ({} bytes)", originalPackagePath, originalFileSize);

            std::ifstream pkgFile(std::string(originalPackagePath), std::ios::binary);
            if (!pkgFile.is_open())
            {
                MOSAIC_LOG_ERROR("RestApiHandler", "Failed to open package file: {}", originalPackagePath);
                return ApiResponse::serverError("Failed to read package file").toHttpResponse(500);
            }

            String pkgContent((std::istreambuf_iterator<char>(pkgFile)), std::istreambuf_iterator<char>());
            pkgFile.close();

            String fileName = id + "-" + extension->version + ".mosaicpkg";

            HttpResponse response;
            response.statusCode = 200;
            response.statusMessage = "OK";
            response.contentType = "application/octet-stream";
            response.body = pkgContent;
            response.setHeader("Content-Disposition", "attachment; filename=\"" + fileName + "\"");
            response.setHeader("Content-Length", StringUtilities::toString(originalFileSize));
            response.setCors();

            MOSAIC_LOG_INFO("RestApiHandler", "Downloaded extension {} for platform {} ({} bytes)", id, platform, originalFileSize);

            // Record the download for statistics with user hash and IP
            String userKey = request.getHeader("X-User-Key", request.getQueryParam("userKey"));
            String ip = request.remoteAddr;
            marketplaceService->recordDownload(id, extension->version, platform, userKey, ip);

            return response;
        }
        catch (const std::exception& e)
        {
            MOSAIC_LOG_ERROR("RestApiHandler", "Download error: {}", e.what());
            return handleError(e);
        }
    }

    HttpResponse RestApiHandler::getDownloadUrl(HttpRequest const& request)
    {
        try
        {
            // TODO: Generate download URLs
            return ApiResponse::serverError("Download URLs not implemented yet").toHttpResponse(501);
        }
        catch (const std::exception& e)
        {
            return handleError(e);
        }
    }

    HttpResponse RestApiHandler::submitRating(HttpRequest const& request)
    {
        try
        {
            if (!marketplaceService)
            {
                return ApiResponse::serverError("Marketplace service not available").toHttpResponse(500);
            }

            // Extract extension ID from path
            auto it = request.pathParams.find("id");
            if (it == request.pathParams.end() || it->second.isEmpty())
            {
                return ApiResponse::error("Extension ID is required").toHttpResponse(400);
            }

            String extensionId = it->second;

            // Parse JSON body
            nlohmann::json requestBody;
            try
            {
                requestBody = nlohmann::json::parse(request.body);
            }
            catch (const std::exception& e)
            {
                return ApiResponse::error("Invalid JSON in request body").toHttpResponse(400);
            }

            // Extract rating from body
            if (!requestBody.contains("rating") || !requestBody["rating"].is_number_integer())
            {
                return ApiResponse::error("Rating field is required and must be an integer").toHttpResponse(400);
            }

            int rating = requestBody["rating"];
            if (rating < 1 || rating > 5)
            {
                return ApiResponse::error("Rating must be between 1 and 5").toHttpResponse(400);
            }

            String userKey = request.getHeader("X-User-Key", request.getQueryParam("userKey"));
            bool success = marketplaceService->submitRating(extensionId, rating, userKey);

            if (success)
            {
                nlohmann::json response;
                response["message"] = "Rating submitted successfully";
                response["extensionId"] = extensionId;
                response["rating"] = rating;

                return corsResponse(ApiResponse::success(response.dump()).toHttpResponse(), request);
            }
            else
            {
                return ApiResponse::serverError("Failed to submit rating").toHttpResponse(500);
            }
        }
        catch (const std::exception& e)
        {
            return handleError(e);
        }
    }

    HttpResponse RestApiHandler::removeRating(HttpRequest const& request)
    {
        try
        {
            if (!marketplaceService)
            {
                return ApiResponse::serverError("Marketplace service not available").toHttpResponse(500);
            }

            // Extract extension ID from path
            auto it = request.pathParams.find("id");
            if (it == request.pathParams.end() || it->second.isEmpty())
            {
                return ApiResponse::error("Extension ID is required", 400).toHttpResponse(400);
            }

            String extensionId = it->second;

            String userKey = request.getHeader("X-User-Key", request.getQueryParam("userKey"));
            if (userKey.isEmpty())
            {
                return ApiResponse::unauthorized("Missing user key").toHttpResponse(401);
            }
            bool success = marketplaceService->removeRating(extensionId, userKey);

            if (success)
            {
                nlohmann::json response;
                response["message"] = "Your rating was removed";
                response["extensionId"] = extensionId;

                return corsResponse(ApiResponse::success(response.dump()).toHttpResponse(), request);
            }
            else
            {
                return ApiResponse::serverError("Failed to remove rating").toHttpResponse(500);
            }
        }
        catch (const std::exception& e)
        {
            return handleError(e);
        }
    }

    HttpResponse RestApiHandler::getRatings(HttpRequest const& request)
    {
        try
        {
            if (!marketplaceService)
            {
                return ApiResponse::serverError("Marketplace service not available").toHttpResponse(500);
            }

            // Extract extension ID from path
            auto it = request.pathParams.find("id");
            if (it == request.pathParams.end() || it->second.isEmpty())
            {
                return ApiResponse::error("Extension ID is required").toHttpResponse(400);
            }

            String extensionId = it->second;

            // Parse pagination parameters
            int page = parseIntParam(request, "page", 1).getValueOr(1);
            int pageSize = parseIntParam(request, "pageSize", 20).getValueOr(20);

            // Limit page size for safety
            if (pageSize > 100)
                pageSize = 100;
            if (pageSize < 1)
                pageSize = 20;
            if (page < 1)
                page = 1;

            // Get ratings from service
            auto ratings = marketplaceService->getRatings(extensionId, page, pageSize);

            nlohmann::json response;
            response["ratings"] = nlohmann::json::array();

            for (const auto& rating : ratings)
            {
                nlohmann::json ratingJson;
                ratingJson["rating"] = rating.rating;
                ratingJson["createdAt"] = rating.createdAt;
                response["ratings"].push_back(ratingJson);
            }

            response["page"] = page;
            response["pageSize"] = pageSize;
            response["extensionId"] = extensionId;

            return corsResponse(ApiResponse::success(response.dump()).toHttpResponse(), request);
        }
        catch (const std::exception& e)
        {
            return handleError(e);
        }
    }

    HttpResponse RestApiHandler::getStats(HttpRequest const& request)
    {
        try
        {
            if (!marketplaceService)
            {
                return ApiResponse::serverError("Marketplace service not available").toHttpResponse(500);
            }

            auto stats = marketplaceService->getStats();

            nlohmann::json json;
            json["totalExtensions"] = stats.totalExtensions;
            json["totalDownloads"] = stats.totalDownloads;
            json["totalRatings"] = stats.totalRatings;
            json["averageRating"] = stats.averageRating;
            json["featuredExtensions"] = stats.featuredExtensions;
            json["categoryCounts"] = stats.categoryCounts;
            json["platformCounts"] = stats.platformCounts;

            return corsResponse(ApiResponse::success(json.dump()).toHttpResponse(), request);
        }
        catch (const std::exception& e)
        {
            return handleError(e);
        }
    }

    HttpResponse RestApiHandler::getAccount(HttpRequest const& request)
    {
        nlohmann::json info;
        String userKey = request.getHeader("X-User-Key", request.getQueryParam("userKey"));
        info["userKey"] = userKey;
        if (!database)
        {
            return ApiResponse::serverError("Database not available").toHttpResponse(500);
        }

        if (userKey.isEmpty())
        {
            return ApiResponse::unauthorized("Missing user key").toHttpResponse(401);
        }

        if (!userKey.isEmpty() && database)
        {
            auto user = database->getUserByEmail(userKey);
            if (user)
            {
                info["email"] = user->email;
                info["username"] = user->username;
                if (!user->name.isEmpty())
                    info["name"] = user->name;
                info["passwordNeedsReset"] = user->passwordNeedsReset;
                info["verified"] = user->verified;
                info["isAdmin"] = user->isAdmin;
                return corsResponse(ApiResponse::success(info.dump()).toHttpResponse(), request);
            }
        }
        return ApiResponse::unauthorized("Invalid or deleted user").toHttpResponse(401);
    }

    HttpResponse RestApiHandler::deleteAccount(HttpRequest const& request)
    {
        try
        {
            if (!marketplaceService || !database)
            {
                return ApiResponse::serverError("Required services not available").toHttpResponse(500);
            }

            String userKey = request.getHeader("X-User-Key", request.getQueryParam("userKey"));
            if (userKey.isEmpty())
            {
                return ApiResponse::error("Missing user key").toHttpResponse(400);
            }

            bool ok = marketplaceService->deleteUserData(userKey);
            if (ok)
            {
                // Remove the user record itself
                bool userDeleted = database->deleteUserByEmail(userKey);
                if (!userDeleted)
                    return ApiResponse::serverError("Failed to delete user").toHttpResponse(500);

                nlohmann::json res;
                res["message"] = "Account deleted";
                return corsResponse(ApiResponse::success(res.dump()).toHttpResponse(), request);
            }

            return ApiResponse::serverError("Failed to delete account data").toHttpResponse(500);
        }
        catch (const std::exception& e)
        {
            return handleError(e);
        }
    }

    HttpResponse RestApiHandler::registerAccount(HttpRequest const& request)
    {
        try
        {
            if (!marketplaceService)
            {
                return ApiResponse::serverError("Marketplace service not available").toHttpResponse(500);
            }
            // Parse JSON body: username, email, password (plain here; ideally hash client-side or TLS)
            nlohmann::json body;
            try
            {
                body = nlohmann::json::parse(request.body);
            }
            catch (...)
            {
                return badRequest("Invalid JSON");
            }

            String username = StringUtilities::trimmed(body.value("username", ""));
            String email = StringUtilities::trimmed(body.value("email", ""));
            String password = StringUtilities::trimmed(body.value("password", ""));
            MOSAIC_LOG_INFO("Account", "Register: email='{}' user='{}'", email, username);
            if (username.getCount() < 2 || email.isEmpty() || password.getCount() < 8)
            {
                return badRequest("Invalid fields");
            }
            // Basic format checks
            auto isValidEmail = [](String const& e)
            {
                return e.findFirstOf('@') != String::InvalidIndex && e.findFirstOf('.') != String::InvalidIndex;
            };
            auto isValidUsername = [](String const& u)
            {
                if (u.getCount() < 2)
                    return false;
                for (char c : u)
                {
                    if (!(std::isalnum((unsigned char)c) || c == '_' || c == '-' || c == '.'))
                        return false;
                }
                return true;
            };
            if (!isValidUsername(username))
                return badRequest("Invalid username format");
            if (!isValidEmail(email))
                return badRequest("Invalid email format");

            if (!database)
            {
                return ApiResponse::serverError("Database not available").toHttpResponse(500);
            }

            // Username handling: allow resume if same username+email pending verification
            if (database->usernameExists(username))
            {
                auto existing = database->getUserByUsername(username);
                if (existing && !existing->verified && StringUtilities::equalsIgnoreCase(existing->email, email))
                {
                    return ApiResponse::error("Email already registered; verification pending").toHttpResponse(400);
                }
                return ApiResponse::error("Username already taken").toHttpResponse(400);
            }

            if (database->emailExists(email))
            {
                return ApiResponse::error("Email already registered").toHttpResponse(400);
            }

            // Simple token and id
            String token = StringUtilities::toString(std::hash<String>{}(email + username + StringUtilities::toString(std::time(nullptr))));
            UserAccount user;
            user.id = StringUtilities::toString(std::hash<String>{}(email));
            user.username = username;
            user.email = email;
            user.name = body.value("name", "");
            user.passwordHash = password; // NOTE: replace with proper hashing in production
            user.verified = false;
            user.verifyToken = token;
            if (!database->createUser(user))
            {
                MOSAIC_LOG_ERROR("Account", "Register: create user failed for email='{}'", email);
                return ApiResponse::serverError("Failed to create user").toHttpResponse(500);
            }
            // Bootstrap: first user becomes admin
            {
                auto allUsers = database->getUsers();
                if (allUsers.getCount() == 1)
                {
                    database->setUserAdminByEmail(email, true);
                }
            }
            MOSAIC_LOG_INFO("Account", "Register: user created email='{}' token='{}'", email, token);
            // Send verification email server-side if SMTP enabled
            nlohmann::json res;
            res["token"] = token;

            auto const& smtp = config->getServices().smtp;
            if (smtp.enabled)
            {
                // Build simple email body with link back to server
                String subject = "✉️ Mosaic Account Verification";
                String base = String("http://") + config->getServer().host + ":" + StringUtilities::toString(config->getServer().port);
                String verifyUrl = base + "/browser/verify?token=" + token;
                String body = String("Hello ") + username + " 👋,\n\n";
                body += "🖱️ Please verify your Mosaic account by clicking  this link:\n" + verifyUrl + "\n\n";
                body += "🙏 Thank you for trying Mosaic. If you didn't request this, please ignore this email.";

                Network::SmtpClient client;
                client.setServer(smtp.host, smtp.port, smtp.ssl);
                client.setAuth(smtp.username, smtp.password);
                String error;
                bool ok = false;
                if (smtp.host.isEmpty() || smtp.host == "direct")
                {
                    ok = client.sendDirect(smtp.from, email, subject, body, error);
                }
                else
                {
                    ok = client.send(smtp.from, email, subject, body, error);
                }
                if (!ok)
                {
                    MOSAIC_LOG_ERROR("Account", "SMTP send failed: {}", error);
                }
                else
                {
                    MOSAIC_LOG_INFO("Account", "Verification email sent to '{}'", email);
                }
            }

            return corsResponse(ApiResponse::success(res.dump()).toHttpResponse(), request);
        }
        catch (const std::exception& e)
        {
            return handleError(e);
        }
    }

    HttpResponse RestApiHandler::verifyAccount(HttpRequest const& request)
    {
        try
        {
            String token = request.getQueryParam("token");
            MOSAIC_LOG_INFO("Account", "Verify: token='{}'", token);
            if (token.isEmpty())
            {
                return badRequest("Missing token");
            }

            if (!database)
            {
                return ApiResponse::serverError("Database not available").toHttpResponse(500);
            }
            bool ok = database->verifyUserByToken(token);
            MOSAIC_LOG_INFO("Account", "Verify: result={}", ok ? "ok" : "failed");
            nlohmann::json res;
            res["verified"] = ok;
            return corsResponse(ApiResponse::success(res.dump()).toHttpResponse(), request);
        }
        catch (const std::exception& e)
        {
            return handleError(e);
        }
    }

    HttpResponse RestApiHandler::verifyStatus(HttpRequest const& request)
    {
        try
        {
            String token = request.getQueryParam("token");
            if (token.isEmpty())
                return badRequest("Missing token");
            if (!database)
                return ApiResponse::serverError("Database not available").toHttpResponse(500);
            auto user = database->getUserByVerifyToken(token);
            nlohmann::json res;
            bool verified = false;
            if (user)
            {
                verified = user->verified;
            }
            else
            {
                // If token no longer exists, it has likely been consumed by the verify link
                // Treat this as verified for the polling UX
                verified = true;
            }
            res["verified"] = verified;
            return corsResponse(ApiResponse::success(res.dump()).toHttpResponse(), request);
        }
        catch (const std::exception& e)
        {
            return handleError(e);
        }
    }

    HttpResponse RestApiHandler::loginAccount(HttpRequest const& request)
    {
        try
        {
            if (!database)
            {
                return ApiResponse::serverError("Database not available").toHttpResponse(500);
            }
            nlohmann::json body;
            try
            {
                body = nlohmann::json::parse(request.body);
            }
            catch (...)
            {
                return badRequest("Invalid JSON");
            }

            String email = StringUtilities::trimmed(body.value("email", ""));
            String password = body.value("password", "");
            if (email.isEmpty() || password.isEmpty())
                return badRequest("Missing email or password");
            auto user = database->getUserByEmail(email);
            if (!user)
                return ApiResponse::unauthorized("Invalid credentials").toHttpResponse(401);
            if (!user->verified)
            {
                nlohmann::json res;
                res["verifyPending"] = true;
                res["email"] = email;
                return corsResponse(ApiResponse::success(res.dump()).toHttpResponse(403), request);
            }

            if (user->passwordNeedsReset)
            {
                String token = StringUtilities::toString(std::hash<String>{}(email + StringUtilities::toString(std::time(nullptr))));
                passwordResetTokens[token] = email;
                nlohmann::json res;
                res["resetToken"] = token;
                res["email"] = email;
                return corsResponse(ApiResponse::success(res.dump()).toHttpResponse(409), request);
            }
            // Plain compare for demo; replace with hash compare later
            if (user->passwordHash != password)
                return ApiResponse::unauthorized("Invalid credentials").toHttpResponse(401);
            nlohmann::json res;
            res["userKey"] = email;
            res["email"] = user->email;
            res["username"] = user->username;
            res["isAdmin"] = user->isAdmin;
            return corsResponse(ApiResponse::success(res.dump()).toHttpResponse(), request);
        }
        catch (const std::exception& e)
        {
            return handleError(e);
        }
    }

    HttpResponse RestApiHandler::changePassword(HttpRequest const& request)
    {
        try
        {
            if (!database)
                return ApiResponse::serverError("Database not available").toHttpResponse(500);

            String userKey = request.getHeader("X-User-Key", request.getQueryParam("userKey"));
            if (userKey.isEmpty())
                return ApiResponse::unauthorized("Unauthorized").toHttpResponse(401);

            nlohmann::json body;
            try
            {
                body = nlohmann::json::parse(request.body);
            }
            catch (...)
            {
                return badRequest("Invalid JSON");
            }

            String current = body.value("current", "");
            String next = body.value("next", "");
            if (current.isEmpty() || next.getCount() < 8)
                return badRequest("Invalid password");
            if (current == next)
                return badRequest("New password must be different");

            auto user = database->getUserByEmail(userKey);
            if (!user)
                return ApiResponse::unauthorized("Unauthorized").toHttpResponse(401);
            if (user->passwordHash != current)
                return ApiResponse::unauthorized("Invalid current password").toHttpResponse(401);

            // Update stored password
            user->passwordHash = next;
            if (!database->updateUserPasswordByEmail(user->email, next))
                return ApiResponse::serverError("Failed to update password").toHttpResponse(500);

            // Clear forced reset flag after successful change
            database->updateUserPasswordNeedsResetByEmail(user->email, false);

            nlohmann::json res;
            res["message"] = "Password updated";
            return corsResponse(ApiResponse::success(res.dump()).toHttpResponse(), request);
        }
        catch (const std::exception& e)
        {
            return handleError(e);
        }
    }

    HttpResponse RestApiHandler::requestPasswordReset(HttpRequest const& request)
    {
        try
        {
            if (!database)
                return ApiResponse::serverError("Database not available").toHttpResponse(500);
            nlohmann::json body;
            try
            {
                body = nlohmann::json::parse(request.body);
            }
            catch (...)
            {
                return badRequest("Invalid JSON");
            }

            String email = StringUtilities::trimmed(body.value("email", ""));
            if (email.isEmpty())
                return badRequest("Missing email");
            auto user = database->getUserByEmail(email);
            if (!user)
                return ApiResponse::success("{}").toHttpResponse(200); // don't reveal
            // generate token and store in-memory (non-persistent demo)
            String token = StringUtilities::toString(std::hash<String>{}(email + StringUtilities::toString(std::time(nullptr))));
            passwordResetTokens[token] = email;
            // send email with link
            auto const& smtpCfg = config->getServices().smtp;
            if (smtpCfg.enabled)
            {
                String subject = "🔑 Mosaic Password Reset";
                String base = String("http://") + config->getServer().host + ":" + StringUtilities::toString(config->getServer().port);
                String url = base + "/browser/account?reset=" + token;
                String content = String("Hello ") + (user->username.isEmpty() ? "" : user->username + " ") + "👋,\n\n";
                content += "Click this link to reset your password:\n" + url + "\n\nIf you didn't request this, ignore this email.";
                Network::SmtpClient client;
                client.setServer(smtpCfg.host, smtpCfg.port, smtpCfg.ssl);
                client.setAuth(smtpCfg.username, smtpCfg.password);
                String error;
                bool ok = false;
                if (smtpCfg.host.isEmpty() || smtpCfg.host == "direct")
                    ok = client.sendDirect(smtpCfg.from, email, subject, content, error);
                else
                    ok = client.send(smtpCfg.from, email, subject, content, error);
                if (!ok)
                    MOSAIC_LOG_ERROR("Account", "Reset email failed: {}", error);
            }

            return ApiResponse::success("{}").toHttpResponse(200);
        }
        catch (const std::exception& e)
        {
            return handleError(e);
        }
    }

    HttpResponse RestApiHandler::resetPasswordWithToken(HttpRequest const& request)
    {
        try
        {
            if (!database)
                return ApiResponse::serverError("Database not available").toHttpResponse(500);
            nlohmann::json body;
            try
            {
                body = nlohmann::json::parse(request.body);
            }
            catch (...)
            {
                return badRequest("Invalid JSON");
            }

            String token = body.value("token", "");
            String next = body.value("next", "");
            if (token.isEmpty() || next.getCount() < 8)
                return badRequest("Invalid request");
            auto it = passwordResetTokens.find(token);
            if (it == passwordResetTokens.end())
                return ApiResponse::unauthorized("Invalid or expired token").toHttpResponse(401);
            String email = it->second;
            passwordResetTokens.remove(it);
            // Ensure new password differs from current
            auto user = database->getUserByEmail(email);
            if (user.hasValue())
            {
                if (user->passwordHash == next)
                    return badRequest("New password must be different");
            }

            if (!database->updateUserPasswordByEmail(email, next))
                return ApiResponse::serverError("Failed to update password").toHttpResponse(500);
            database->updateUserPasswordNeedsResetByEmail(email, false);
            nlohmann::json res;
            res["message"] = "Password updated";
            return ApiResponse::success(res.dump()).toHttpResponse(200);
        }
        catch (const std::exception& e)
        {
            return handleError(e);
        }
    }

    HttpResponse RestApiHandler::inspectPasswordResetToken(HttpRequest const& request)
    {
        try
        {
            String token = request.getQueryParam("token");
            if (token.isEmpty())
                return badRequest("Missing token");
            auto it = passwordResetTokens.find(token);
            nlohmann::json res;
            if (it == passwordResetTokens.end())
            {
                res["valid"] = false;
            }
            else
            {
                res["valid"] = true;
                res["email"] = it->second;
            }

            return ApiResponse::success(res.dump()).toHttpResponse(200);
        }
        catch (const std::exception& e)
        {
            return handleError(e);
        }
    }

    HttpResponse RestApiHandler::resendVerification(HttpRequest const& request)
    {
        try
        {
            if (!database)
                return ApiResponse::serverError("Database not available").toHttpResponse(500);

            nlohmann::json body;
            try
            {
                body = nlohmann::json::parse(request.body);
            }
            catch (...)
            {
                return badRequest("Invalid JSON");
            }

            String email = StringUtilities::trimmed(body.value("email", ""));
            if (email.isEmpty())
                return badRequest("Missing email");

            auto user = database->getUserByEmail(email);
            if (!user)
                return ApiResponse::success("{}").toHttpResponse(200);
            if (user->verified)
                return ApiResponse::success("{}").toHttpResponse(200);

            String newToken = StringUtilities::toString(std::hash<String>{}(email + StringUtilities::toString(std::time(nullptr))));
            database->updateVerifyTokenByEmail(email, newToken);

            auto const& smtpCfg = config->getServices().smtp;
            if (smtpCfg.enabled)
            {
                String subject = "✉️ Mosaic Account Verification";
                String base = String("http://") + config->getServer().host + ":" + StringUtilities::toString(config->getServer().port);
                String verifyUrl = base + "/browser/verify?token=" + newToken;
                String bodyText = String("Hello ") + user->username + " 👋,\n\n";
                bodyText += "🖱️ Please verify your Mosaic account by clicking  this link:\n" + verifyUrl + "\n\n";
                bodyText += "🙏 Thank you for trying Mosaic. If you didn't request this, please ignore this email.";
                Network::SmtpClient client;
                client.setServer(smtpCfg.host, smtpCfg.port, smtpCfg.ssl);
                client.setAuth(smtpCfg.username, smtpCfg.password);
                String error;
                bool ok = false;
                if (smtpCfg.host.isEmpty() || smtpCfg.host == "direct")
                    ok = client.sendDirect(smtpCfg.from, email, subject, bodyText, error);
                else
                    ok = client.send(smtpCfg.from, email, subject, bodyText, error);
                if (!ok)
                    MOSAIC_LOG_ERROR("Account", "Resend verify failed: {}", error);
            }

            nlohmann::json res;
            res["sent"] = true;
            res["token"] = newToken;
            return corsResponse(ApiResponse::success(res.dump()).toHttpResponse(), request);
        }
        catch (const std::exception& e)
        {
            return handleError(e);
        }
    }

    HttpResponse RestApiHandler::listUsers(HttpRequest const& request)
    {
        try
        {
            // Admin-only
            String key = request.getHeader("X-User-Key", request.getQueryParam("userKey"));
            if (key.isEmpty())
                return ApiResponse::unauthorized("Unauthorized").toHttpResponse(401);
            auto me = database ? database->getUserByEmail(key) : Optional<UserAccount>{};
            if (!me || !me->verified || !me->isAdmin)
                return ApiResponse::unauthorized("Unauthorized").toHttpResponse(401);
            if (!database)
                return ApiResponse::serverError("Database not available").toHttpResponse(500);
            auto users = database->getUsers();
            nlohmann::json arr = nlohmann::json::array();

            for (auto const& u : users)
            {
                nlohmann::json j;
                j["id"] = u.id;
                j["username"] = u.username;
                j["name"] = u.name;
                j["email"] = u.email;
                j["passwordNeedsReset"] = u.passwordNeedsReset;
                j["verified"] = u.verified;
                j["createdAt"] = u.createdAt;
                arr.push_back(j);
            }

            return corsResponse(ApiResponse::success(arr.dump()).toHttpResponse(), request);
        }
        catch (const std::exception& e)
        {
            return handleError(e);
        }
    }

    HttpResponse RestApiHandler::getUser(HttpRequest const& request)
    {
        try
        {
            // Admin-only
            String key = request.getHeader("X-User-Key", request.getQueryParam("userKey"));
            if (key.isEmpty())
                return ApiResponse::unauthorized("Unauthorized").toHttpResponse(401);
            auto me = database ? database->getUserByEmail(key) : Optional<UserAccount>{};
            if (!me || !me->verified || !me->isAdmin)
                return ApiResponse::unauthorized("Unauthorized").toHttpResponse(401);
            if (!database)
                return ApiResponse::serverError("Database not available").toHttpResponse(500);
            String email = request.getPathParam("email");
            if (email.isEmpty())
                return badRequest("Missing email");
            auto user = database->getUserByEmail(email);
            if (!user)
                return ApiResponse::notFound("User not found").toHttpResponse(404);
            nlohmann::json j;
            j["id"] = user->id;
            j["username"] = user->username;
            j["email"] = user->email;
            j["passwordNeedsReset"] = user->passwordNeedsReset;
            j["verified"] = user->verified;
            j["createdAt"] = user->createdAt;
            return corsResponse(ApiResponse::success(j.dump()).toHttpResponse(), request);
        }
        catch (const std::exception& e)
        {
            return handleError(e);
        }
    }

    HttpResponse RestApiHandler::updateUser(HttpRequest const& request)
    {
        try
        {
            // Admin-only
            String key = request.getHeader("X-User-Key", request.getQueryParam("userKey"));
            if (key.isEmpty())
                return ApiResponse::unauthorized("Unauthorized").toHttpResponse(401);
            auto me = database ? database->getUserByEmail(key) : Optional<UserAccount>{};
            if (!me || !me->verified || !me->isAdmin)
                return ApiResponse::unauthorized("Unauthorized").toHttpResponse(401);

            if (!database)
                return ApiResponse::serverError("Database not available").toHttpResponse(500);

            String identifier = request.getPathParam("email");
            if (identifier.isEmpty())
                return badRequest("Missing identifier");

            auto currentUser = database->getUserByEmail(identifier);
            if (!currentUser)
            {
                currentUser = database->getUserByUsername(identifier);
            }

            if (!currentUser)
            {
                return ApiResponse::notFound("User not found").toHttpResponse(404);
            }

            String email = currentUser->email;

            nlohmann::json body;
            try
            {
                body = nlohmann::json::parse(request.body);
            }
            catch (...)
            {
                return badRequest("Invalid JSON");
            }

            String newUsername = body.value("username", "");
            String newName = body.value("name", "");
            String newEmail = body.value("email", "");
            bool hasVerified = body.contains("verified");
            bool verified = body.value("verified", false);
            bool hasPwdReset = body.contains("passwordNeedsReset");
            bool pwdReset = body.value("passwordNeedsReset", false);

            auto isValidEmail = [](String const& e)
            {
                return e.findFirstOf('@') != String::InvalidIndex && e.findFirstOf('.') != String::InvalidIndex;
            };
            auto isValidUsername = [](String const& u)
            {
                if (u.getCount() < 2)
                    return false;
                for (char c : u)
                {
                    if (!(std::isalnum((unsigned char)c) || c == '_' || c == '-' || c == '.'))
                        return false;
                }
                return true;
            };

            if (!newUsername.isEmpty() && !isValidUsername(newUsername))
                return ApiResponse::error("Invalid username format").toHttpResponse(400);

            if (!newEmail.isEmpty())
            {
                if (!isValidEmail(newEmail))
                    return ApiResponse::error("Invalid email format").toHttpResponse(400);
                if (!StringUtilities::equalsIgnoreCase(newEmail, email) && database->emailExists(newEmail))
                    return ApiResponse::error("Email already registered").toHttpResponse(400);
            }

            database->beginTransaction();
            bool ok = true;
            if (!newUsername.isEmpty())
            {
                ok = database->updateUserUsernameByEmail(email, newUsername);
                if (!ok)
                {
                    database->rollbackTransaction();
                    return ApiResponse::serverError("Failed to update username").toHttpResponse(500);
                }
            }

            if (!newName.isEmpty())
            {
                ok = database->updateUserNameByEmail(email, newName);
                if (!ok)
                {
                    database->rollbackTransaction();
                    return ApiResponse::serverError("Failed to update name").toHttpResponse(500);
                }
            }

            String effectiveEmail = email;
            if (!newEmail.isEmpty())
            {
                ok = database->updateUserEmail(email, newEmail);
                if (!ok)
                {
                    database->rollbackTransaction();
                    return ApiResponse::error("Email already registered").toHttpResponse(400);
                }
                effectiveEmail = newEmail;
            }

            if (hasVerified)
            {
                ok = database->updateUserVerifiedByEmail(effectiveEmail, verified);
                if (!ok)
                {
                    database->rollbackTransaction();
                    return ApiResponse::serverError("Failed to update verified").toHttpResponse(500);
                }
            }

            if (hasPwdReset)
            {
                ok = database->updateUserPasswordNeedsResetByEmail(effectiveEmail, pwdReset);
                if (!ok)
                {
                    database->rollbackTransaction();
                    return ApiResponse::serverError("Failed to update password reset flag").toHttpResponse(500);
                }
            }
            database->commitTransaction();

            auto user = database->getUserByEmail(effectiveEmail);
            if (!user)
                return ApiResponse::notFound("User not found").toHttpResponse(404);

            nlohmann::json j;
            j["id"] = user->id;
            j["username"] = user->username;
            j["name"] = user->name;
            j["email"] = user->email;
            j["passwordNeedsReset"] = user->passwordNeedsReset;
            j["verified"] = user->verified;
            j["createdAt"] = user->createdAt;
            return corsResponse(ApiResponse::success(j.dump()).toHttpResponse(), request);
        }
        catch (const std::exception& e)
        {
            return handleError(e);
        }
    }

    HttpResponse RestApiHandler::deleteUser(HttpRequest const& request)
    {
        try
        {
            // Admin-only
            String key = request.getHeader("X-User-Key", request.getQueryParam("userKey"));
            if (key.isEmpty())
                return ApiResponse::unauthorized("Unauthorized").toHttpResponse(401);
            auto me = database ? database->getUserByEmail(key) : Optional<UserAccount>{};
            if (!me || !me->verified || !me->isAdmin)
                return ApiResponse::unauthorized("Unauthorized").toHttpResponse(401);
            if (!database)
                return ApiResponse::serverError("Database not available").toHttpResponse(500);
            String email = request.getPathParam("email");
            if (email.isEmpty())
                return badRequest("Missing email");
            bool ok = database->deleteUserByEmail(email);
            if (!ok)
                return ApiResponse::serverError("Failed to delete user").toHttpResponse(500);
            nlohmann::json j;
            j["deleted"] = true;
            j["email"] = email;
            return corsResponse(ApiResponse::success(j.dump()).toHttpResponse(), request);
        }
        catch (const std::exception& e)
        {
            return handleError(e);
        }
    }

    HttpResponse RestApiHandler::getExtensionStats(HttpRequest const& request)
    {
        try
        {
            // TODO: Implement per-extension statistics
            return ApiResponse::serverError("Extension stats not implemented yet").toHttpResponse(501);
        }
        catch (const std::exception& e)
        {
            return handleError(e);
        }
    }

    HttpResponse RestApiHandler::getHealth(HttpRequest const& request)
    {
        nlohmann::json health;
        health["status"] = "healthy";
        health["timestamp"] = "2024-01-01T00:00:00Z"; // TODO: Real timestamp
        health["services"]["marketplace"] = marketplaceService ? "up" : "down";

        return corsResponse(ApiResponse::success(health.dump()).toHttpResponse(), request);
    }

    HttpResponse RestApiHandler::getInfo(HttpRequest const& request)
    {
        nlohmann::json info;
        info["name"] = "Mosaic Extension Marketplace";
        info["version"] = "1.0.0";
        info["api"]["version"] = "v1";
        info["api"]["endpoints"] = nlohmann::json::array({"/api/v1/extensions",
                                                          "/api/v1/categories",
                                                          "/api/v1/search"});

        return corsResponse(ApiResponse::success(info.dump()).toHttpResponse(), request);
    }

    HttpResponse RestApiHandler::getVersion(HttpRequest const& request)
    {
        nlohmann::json version;
        version["version"] = "1.0.0";
        version["buildDate"] = __DATE__;
        version["buildTime"] = __TIME__;

        return corsResponse(ApiResponse::success(version.dump()).toHttpResponse(), request);
    }

    HttpResponse RestApiHandler::serveImage(HttpRequest const& request)
    {
        try
        {
            String extensionId = request.getPathParam("extensionId");
            String filename = request.getPathParam("filename");

            if (extensionId.isEmpty() || filename.isEmpty())
            {
                return badRequest("Missing extensionId or filename parameters");
            }

            // Validate filename for security (no path traversal)
            if (filename.findFirst("..") != String::InvalidIndex ||
                filename.findFirst("/") != String::InvalidIndex ||
                filename.findFirst("\\") != String::InvalidIndex)
            {
                return badRequest("Invalid filename");
            }

            // Construct the image file path using resolved config path (same as PackageManager)
            String assetsPath = config ? config->getResolvedAssetsPath() : "./server-data/assets";
            String imagePath = assetsPath + "/images/" + extensionId + "/" + filename;

            MOSAIC_LOG_INFO("RestApiHandler", "Serving image request: extensionId={}, filename={}, path={}", extensionId, filename, imagePath);

            // Check if file exists
            if (!FileUtilities::exists(imagePath))
            {
                MOSAIC_LOG_WARNING("RestApiHandler", "Image not found at path: {}", imagePath);

                // List available files in the directory for debugging
                String assetsPathLocal = config ? config->getResolvedAssetsPath() : "./server-data/assets";
                String dirPath = assetsPathLocal + "/images/" + extensionId;
                if (FileUtilities::exists(dirPath))
                {
                    MOSAIC_LOG_INFO("RestApiHandler", "Available files in {}: ", dirPath);

                    for (auto const& p : FileUtilities::listFiles(dirPath))
                    {
                        MOSAIC_LOG_INFO("RestApiHandler", "  - {}", Path(p).filename());
                    }
                }
                else
                {
                    MOSAIC_LOG_WARNING("RestApiHandler", "Directory does not exist: {}", dirPath);
                }

                HttpResponse response;
                response.statusCode = 404;
                response.contentType = "application/json";
                response.body = "{\"error\":\"Image not found\"}";
                return corsResponse(response, request);
            }

            // Get file size
            uintmax_t fileSize = FileUtilities::fileSize(imagePath);
            if (fileSize == static_cast<uintmax_t>(-1))
            {
                return corsResponse(ApiResponse::serverError("Failed to get file size").toHttpResponse(500), request);
            }

            // Read file content
            std::ifstream file(std::string(imagePath), std::ios::binary);
            if (!file.is_open())
            {
                return corsResponse(ApiResponse::serverError("Failed to open image file").toHttpResponse(500), request);
            }

            String fileContent((std::istreambuf_iterator<char>(file)),
                               std::istreambuf_iterator<char>());
            file.close();

            // Determine content type based on file extension
            String contentType = "application/octet-stream"; // default
            String lowerFilename = filename;
            std::transform(lowerFilename.begin(), lowerFilename.end(), lowerFilename.begin(), ::tolower);

            if (lowerFilename.endsWith(".png"))
                contentType = "image/png";
            else if (lowerFilename.endsWith(".jpg") || lowerFilename.endsWith(".jpeg"))
                contentType = "image/jpeg";
            else if (lowerFilename.endsWith(".gif"))
                contentType = "image/gif";
            else if (lowerFilename.endsWith(".svg"))
                contentType = "image/svg+xml";
            else if (lowerFilename.endsWith(".ico"))
                contentType = "image/x-icon";

            // Create response
            HttpResponse response;
            response.statusCode = 200;
            response.contentType = contentType;
            response.body = fileContent;
            response.setHeader("Content-Length", StringUtilities::toString(fileSize));
            response.setHeader("Cache-Control", "public, max-age=3600"); // Cache for 1 hour

            return corsResponse(response, request);
        }
        catch (const std::exception& e)
        {
            MOSAIC_LOG_ERROR("RestApiHandler", "Error serving image: {}", e.what());
            return corsResponse(ApiResponse::serverError("Failed to serve image").toHttpResponse(500), request);
        }
    }

    HttpResponse RestApiHandler::getAccountActivity(HttpRequest const& request)
    {
        try
        {
            String userKey = request.getHeader("X-User-Key", request.getQueryParam("userKey"));
            if (userKey.isEmpty())
            {
                return ApiResponse::unauthorized("Missing user key").toHttpResponse(401);
            }

            if (!database)
            {
                return ApiResponse::serverError("Database not available").toHttpResponse(500);
            }

            auto rated = database->getUserRatingsActivity(userKey);
            auto purchased = database->getUserPurchasesActivity(userKey);

            nlohmann::json out;
            out["rated"] = nlohmann::json::array();

            for (const auto& a : rated)
            {
                nlohmann::json item = nlohmann::json::parse(serializeExtension(a.extension));
                item["activityAt"] = a.activityAt;
                item["rating"] = a.rating;
                out["rated"].push_back(item);
            }
            out["purchased"] = nlohmann::json::array();

            for (const auto& a : purchased)
            {
                nlohmann::json item = nlohmann::json::parse(serializeExtension(a.extension));
                item["activityAt"] = a.activityAt;
                out["purchased"].push_back(item);
            }

            return corsResponse(ApiResponse::success(out.dump()).toHttpResponse(), request);
        }
        catch (const std::exception& e)
        {
            return handleError(e);
        }
    }

    ExtensionFilter RestApiHandler::parseFilter(HttpRequest const& request)
    {
        ExtensionFilter filter;

        filter.category = request.getQueryParam("category");
        filter.platform = request.getQueryParam("platform");
        filter.query = request.getQueryParam("q");
        filter.author = request.getQueryParam("author");
        filter.sortBy = request.getQueryParam("sort", "name");
        filter.ascending = parseBoolParam(request, "asc", true).getValueOr(true);
        filter.page = parseIntParam(request, "page", 1).getValueOr(1);
        filter.pageSize = parseIntParam(request, "pageSize", 20).getValueOr(20);
        // featuredOnly removed from simplified schema
        // filter.featuredOnly = parseBoolParam(request, "featured", false).getValueOr(false);

        return applySafeDefaults(filter);
    }

    String RestApiHandler::serializeExtensions(const Vector<DatabaseExtension>& extensions)
    {
        nlohmann::json array = nlohmann::json::array();

        for (const auto& ext : extensions)
        {
            nlohmann::json json;
            json["id"] = ext.id;
            json["name"] = ext.name;
            json["title"] = ext.title;
            json["version"] = ext.version;
            json["description"] = ext.description;
            json["author"] = ext.author;
            // homepage and license removed from simplified schema
            // json["homepage"] = ext.homepage;
            // json["license"] = ext.license;
            json["categories"] = ext.categories;
            json["platforms"] = ext.platforms;
            json["images"] = ext.images;
            json["rating"] = ext.ratingAverage;
            json["ratingCount"] = ext.ratingCount;
            json["downloadCount"] = ext.downloadCount;
            json["packageSize"] = ext.packageSize;
            json["createdAt"] = ext.createdAt;
            json["updatedAt"] = ext.updatedAt;

            if (!ext.icon.isEmpty())
                json["icon"] = ext.icon;
            if (!ext.tags.isEmpty())
                json["tags"] = ext.tags;

            array.push_back(json);
        }

        return array.dump();
    }

    String RestApiHandler::serializeExtension(const DatabaseExtension& extension)
    {
        nlohmann::json json;
        json["id"] = extension.id;
        json["name"] = extension.name;
        json["title"] = extension.title;
        json["version"] = extension.version;
        json["description"] = extension.description;
        json["author"] = extension.author;
        // homepage and license removed from simplified schema
        // json["homepage"] = extension.homepage;
        // json["license"] = extension.license;
        json["categories"] = extension.categories;
        json["platforms"] = extension.platforms;
        {
            Vector<String> imageBuffers;
            String iconBase = extension.icon;
            if (!iconBase.isEmpty())
            {
                size_t p = iconBase.findLastOf('/');
                if (p != String::InvalidIndex && p + 1 < iconBase.getCount())
                    iconBase = iconBase.substring(p + 1);
            }
            for (const auto& imageBuffer : extension.images)
            {
                String name = imageBuffer;
                size_t ps = name.findLastOf('/');
                if (ps != String::InvalidIndex && ps + 1 < name.getCount())
                    name = name.substring(ps + 1);
                if (!iconBase.isEmpty() && name == iconBase)
                    continue;
                imageBuffers.append(imageBuffer);
            }
            json["images"] = imageBuffers;
        }
        json["rating"] = extension.ratingAverage;
        json["ratingCount"] = extension.ratingCount;
        json["downloadCount"] = extension.downloadCount;
        json["packageSize"] = extension.packageSize;
        json["createdAt"] = extension.createdAt;
        json["updatedAt"] = extension.updatedAt;

        if (!extension.icon.isEmpty())
            json["icon"] = extension.icon;
        if (!extension.tags.isEmpty())
            json["tags"] = extension.tags;

        return json.dump();
    }

    String RestApiHandler::serializeCategories(const Vector<String>& categories)
    {
        nlohmann::json array = nlohmann::json::array();

        for (const auto& category : categories)
        {
            array.push_back(category);
        }

        return array.dump();
    }

    String RestApiHandler::serializeRatings(const Vector<ExtensionRating>& ratings)
    {
        nlohmann::json array = nlohmann::json::array();

        for (const auto& rating : ratings)
        {
            nlohmann::json json;
            json["rating"] = rating.rating;
            // review removed from simplified schema
            // json["review"] = rating.review;
            json["createdAt"] = rating.createdAt;
            // Note: userId is hashed, so we don't expose it

            array.push_back(json);
        }

        return array.dump();
    }

    SortedMap<String, String> RestApiHandler::buildPaginationMeta(const ExtensionFilter& filter, int totalCount)
    {
        SortedMap<String, String> meta;

        meta["page"] = StringUtilities::toString(filter.page);
        meta["pageSize"] = StringUtilities::toString(filter.pageSize);
        meta["totalResults"] = StringUtilities::toString(totalCount);
        meta["totalPages"] = StringUtilities::toString((totalCount + filter.pageSize - 1) / filter.pageSize);

        return meta;
    }

    ExtensionFilter RestApiHandler::applySafeDefaults(const ExtensionFilter& filter)
    {
        ExtensionFilter safeFilter = filter;

        // Clamp page size to reasonable limits
        safeFilter.pageSize = std::max(1, std::min(safeFilter.pageSize, 100));

        // Ensure page is at least 1
        safeFilter.page = std::max(1, safeFilter.page);

        // Validate sort field
        if (safeFilter.sortBy != "name" && safeFilter.sortBy != "rating" &&
            safeFilter.sortBy != "downloads" && safeFilter.sortBy != "updated")
        {
            safeFilter.sortBy = "name";
        }

        return safeFilter;
    }

    // Validation methods
    bool RestApiHandler::validateRequest(HttpRequest const& request)
    {
        return true;
    } // TODO
    bool RestApiHandler::validatePublishRequest(HttpRequest const& request)
    {
        return true;
    } // TODO
    bool RestApiHandler::validateRatingRequest(HttpRequest const& request)
    {
        return true;
    } // TODO
    bool RestApiHandler::validateApiKey(String const& apiKey)
    {
        return true;
    } // TODO

    // Request parsing helpers
    String RestApiHandler::getRequestBody(HttpRequest const& request)
    {
        return request.body;
    }
    SortedMap<String, String> RestApiHandler::parseJsonBody(String const& json)
    {
        return {};
    } // TODO

    Optional<int> RestApiHandler::parseIntParam(HttpRequest const& request, String const& param, int defaultValue)
    {
        String value = request.getQueryParam(param);
        if (value.isEmpty())
            return defaultValue;

        try
        {
            return StringUtilities::tryParseInt32(value).getValueOr(0);
        }
        catch (...)
        {
            return defaultValue;
        }
    }

    Optional<bool> RestApiHandler::parseBoolParam(HttpRequest const& request, String const& param, bool defaultValue)
    {
        String value = request.getQueryParam(param);
        if (value.isEmpty())
            return defaultValue;

        std::transform(value.begin(), value.end(), value.begin(), ::tolower);
        return value == "true" || value == "1" || value == "yes";
    }

    // Response helpers
    HttpResponse RestApiHandler::jsonResponse(const ApiResponse& response, int statusCode)
    {
        return response.toHttpResponse(statusCode);
    }

    HttpResponse RestApiHandler::fileResponse(String const& filePath, String const& contentType)
    {
        // TODO: Implement file serving
        HttpResponse response;
        response.statusCode = 501;
        response.setJson(R"({"error": "File serving not implemented"})");
        return response;
    }

    HttpResponse RestApiHandler::corsResponse(const HttpResponse& response, HttpRequest const& request)
    {
        HttpResponse corsResponse = response;
        corsResponse.setCors(config ? config->getSecurity().allowedOrigins : Vector<String>{"*"});
        return corsResponse;
    }

    // Error handling
    HttpResponse RestApiHandler::handleError(const std::exception& e)
    {
        logError("handleError", e.what());
        return ApiResponse::serverError().toHttpResponse(500);
    }

    HttpResponse RestApiHandler::badRequest(String const& message)
    {
        return ApiResponse::error(message).toHttpResponse(400);
    }

    HttpResponse RestApiHandler::methodNotAllowed(String const& message)
    {
        return ApiResponse::error(message.isEmpty() ? "Method not allowed" : message).toHttpResponse(405);
    }

    HttpResponse RestApiHandler::tooManyRequests(String const& message)
    {
        return ApiResponse::error(message.isEmpty() ? "Too many requests" : message).toHttpResponse(429);
    }

    // Security and rate limiting
    bool RestApiHandler::checkRateLimit(HttpRequest const& request)
    {
        return true;
    } // TODO
    bool RestApiHandler::isAuthorized(HttpRequest const& request)
    {
        return true;
    } // TODO
    String RestApiHandler::extractApiKey(HttpRequest const& request)
    {
        return "";
    } // TODO
    String RestApiHandler::getUserHash(HttpRequest const& request)
    {
        return request.remoteAddr;
    } // Simple fallback

    // Content type handling
    String RestApiHandler::getContentType(String const& filePath)
    {
        return "application/octet-stream";
    } // TODO
    bool RestApiHandler::isJsonRequest(HttpRequest const& request)
    {
        return request.getHeader("Content-Type").findFirst("application/json") != String::InvalidIndex;
    }
    bool RestApiHandler::acceptsJson(HttpRequest const& request)
    {
        return request.getHeader("Accept").findFirst("application/json") != String::InvalidIndex;
    }

    // Logging
    void RestApiHandler::logRequest(HttpRequest const& request, const HttpResponse& response)
    {
        MOSAIC_LOG_INFO("RestApiHandler", "{} {} -> {}", request.method, request.path, response.statusCode);
    }

    void RestApiHandler::logError(String const& endpoint, String const& error)
    {
        MOSAIC_LOG_ERROR("RestApiHandler", "{}: {}", endpoint, error);
    }
}
