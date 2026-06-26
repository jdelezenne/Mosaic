#include "Mosaic/Server/SqliteDatabase.hpp"
#include "Mosaic/Core/Logging.hpp"

#include <chrono>
#include <sqlite3.h>
#include <sstream>

namespace Mosaic::Server
{
    SqliteDatabase::SqliteDatabase(String const& dbPath)
        : dbPath(dbPath)
    {
    }

    SqliteDatabase::~SqliteDatabase()
    {
        close();
    }

    bool SqliteDatabase::initialize()
    {
        if (initialized)
            return true;

        std::lock_guard<std::mutex> lock(dbMutex);

        int result = sqlite3_open(dbPath.asPointer(), &db);
        if (result != SQLITE_OK)
        {
            MOSAIC_LOG_ERROR("SqliteDatabase", "Failed to open database: {}", sqlite3_errmsg(db));
            return false;
        }

        // Enable foreign keys
        sqlite3_exec(db, "PRAGMA foreign_keys = ON;", nullptr, nullptr, nullptr);

        if (!createTables())
        {
            MOSAIC_LOG_ERROR("SqliteDatabase", "Failed to create tables");
            return false;
        }

        initialized = true;
        MOSAIC_LOG_INFO("SqliteDatabase", "Database initialized: {}", dbPath);
        return true;
    }

    bool SqliteDatabase::createTables()
    {
        const String schema = getCreateTablesSQL();

        char* errorMsg = nullptr;

        int result = sqlite3_exec(db, schema.asPointer(), nullptr, nullptr, &errorMsg);

        if (result != SQLITE_OK)
        {
            MOSAIC_LOG_ERROR("SqliteDatabase", "Failed to create tables: {}", errorMsg ? errorMsg : "Unknown error");
            if (errorMsg)
                sqlite3_free(errorMsg);
            return false;
        }

        // Create indexes
        const String indexes = getCreateIndexesSQL();
        result = sqlite3_exec(db, indexes.asPointer(), nullptr, nullptr, &errorMsg);

        if (result != SQLITE_OK)
        {
            MOSAIC_LOG_WARNING("SqliteDatabase", "Failed to create indexes: {}", errorMsg ? errorMsg : "Unknown error");
            if (errorMsg)
                sqlite3_free(errorMsg);
        }

        // Ensure new columns on existing databases
        bool hasName = false;
        bool hasPwdReset = false;
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db, "PRAGMA table_info(users);", -1, &stmt, nullptr) == SQLITE_OK)
        {
            while (sqlite3_step(stmt) == SQLITE_ROW)
            {
                const char* col = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
                if (col)
                {
                    String c = col;

                    if (c == "name")
                        hasName = true;

                    if (c == "password_needs_reset")
                        hasPwdReset = true;
                }
            }
        }

        if (stmt)
        {
            sqlite3_finalize(stmt);
        }

        if (!hasName)
        {
            sqlite3_exec(db, "ALTER TABLE users ADD COLUMN name TEXT;", nullptr, nullptr, nullptr);
        }

        if (!hasPwdReset)
        {
            sqlite3_exec(db, "ALTER TABLE users ADD COLUMN password_needs_reset INTEGER DEFAULT 0;", nullptr, nullptr, nullptr);
            // Leave existing users unset (NULL) as false
            sqlite3_exec(db, "UPDATE users SET password_needs_reset = 0 WHERE password_needs_reset IS NULL;", nullptr, nullptr, nullptr);
        }

        return true;
    }

    void SqliteDatabase::close()
    {
        std::lock_guard<std::mutex> lock(dbMutex);

        if (db)
        {
            sqlite3_close(db);
            db = nullptr;
            initialized = false;
        }
    }

    bool SqliteDatabase::insertExtension(const DatabaseExtension& extension)
    {
        std::lock_guard<std::mutex> lock(dbMutex);

        const String sql = R"(
        INSERT OR REPLACE INTO extensions (
            id, name, title, version, description, author, icon, 
            package_size
        ) VALUES (?, ?, ?, ?, ?, ?, ?, ?)
    )";

        auto stmt = prepareStatement(sql);
        if (!stmt)
            return false;

        bindString(stmt.get(), 1, extension.name); // id = name
        bindString(stmt.get(), 2, extension.name);
        bindString(stmt.get(), 3, extension.title);
        bindString(stmt.get(), 4, extension.version);
        bindString(stmt.get(), 5, extension.description);
        bindString(stmt.get(), 6, extension.author);
        bindString(stmt.get(), 7, extension.icon);
        bindInt(stmt.get(), 8, static_cast<int>(extension.packageSize));

        bool success = executeStatement(stmt.get());

        if (success)
        {
            // Insert categories
            for (const auto& category : extension.categories)
            {
                const String catSql = "INSERT OR IGNORE INTO extension_categories (extension_id, category) VALUES (?, ?)";
                auto catStmt = prepareStatement(catSql);
                bindString(catStmt.get(), 1, extension.name);
                bindString(catStmt.get(), 2, category);
                executeStatement(catStmt.get());
            }

            // Insert platforms
            for (const auto& platform : extension.platforms)
            {
                const String platSql = "INSERT OR IGNORE INTO extension_platforms (extension_id, platform, package_path) VALUES (?, ?, ?)";
                auto platStmt = prepareStatement(platSql);
                bindString(platStmt.get(), 1, extension.name);
                bindString(platStmt.get(), 2, platform);
                bindString(platStmt.get(), 3, ""); // TODO: Set actual package path
                executeStatement(platStmt.get());
            }

            // Insert tags
            for (const auto& tag : extension.tags)
            {
                const String tagSql = "INSERT OR IGNORE INTO extension_tags (extension_id, tag) VALUES (?, ?)";
                auto tagStmt = prepareStatement(tagSql);
                bindString(tagStmt.get(), 1, extension.name);
                bindString(tagStmt.get(), 2, tag);
                executeStatement(tagStmt.get());
            }

            // Clear existing assets for this extension
            const String clearAssetsSql = "DELETE FROM extension_assets WHERE extension_id = ?";
            auto clearStmt = prepareStatement(clearAssetsSql);
            bindString(clearStmt.get(), 1, extension.name);
            executeStatement(clearStmt.get());

            // Insert images
            for (const auto& image : extension.images)
            {
                const String assetSql = "INSERT INTO extension_assets (extension_id, asset_type, asset_path, asset_name) VALUES (?, ?, ?, ?)";
                auto assetStmt = prepareStatement(assetSql);
                bindString(assetStmt.get(), 1, extension.name);
                bindString(assetStmt.get(), 2, "image");
                bindString(assetStmt.get(), 3, image);

                // Extract filename from path for asset_name
                size_t lastSlash = image.findLastOf('/');
                String assetName = (lastSlash != String::noPosition) ? image.substring(lastSlash + 1) : image;
                bindString(assetStmt.get(), 4, assetName);
                executeStatement(assetStmt.get());
            }
        }

        return success;
    }

    bool SqliteDatabase::updateExtension(const DatabaseExtension& extension)
    {
        // For now, same as insert (uses INSERT OR REPLACE)
        return insertExtension(extension);
    }

    bool SqliteDatabase::deleteExtension(String const& id)
    {
        std::lock_guard<std::mutex> lock(dbMutex);

        const String sql = "DELETE FROM extensions WHERE id = ?";
        auto stmt = prepareStatement(sql);
        if (!stmt)
            return false;

        bindString(stmt.get(), 1, id);
        return executeStatement(stmt.get());
    }

    Optional<DatabaseExtension> SqliteDatabase::getExtension(String const& id)
    {
        std::lock_guard<std::mutex> lock(dbMutex);

        const String sql = "SELECT * FROM extensions WHERE id = ?";
        auto stmt = prepareStatement(sql);
        if (!stmt)
            return std::nullopt;

        bindString(stmt.get(), 1, id);

        if (sqlite3_step(stmt.get()) == SQLITE_ROW)
        {
            DatabaseExtension extension = buildExtensionFromRow(stmt.get());
            loadExtensionCategories(extension);
            loadExtensionPlatforms(extension);
            loadExtensionAssets(extension);
            loadExtensionTags(extension);
            return extension;
        }

        return std::nullopt;
    }

    Vector<DatabaseExtension> SqliteDatabase::getExtensions(const ExtensionFilter& filter)
    {
        std::lock_guard<std::mutex> lock(dbMutex);

        String sql = "SELECT * FROM extensions";
        String whereClause = buildWhereClause(filter);
        String orderClause = buildOrderByClause(filter);

        if (!whereClause.isEmpty())
            sql += " WHERE " + whereClause;

        sql += orderClause;

        // Add pagination
        sql += " LIMIT ? OFFSET ?";

        auto stmt = prepareStatement(sql);
        if (!stmt)
            return {};

        int paramIndex = 1;

        // Bind parameters for WHERE clause (order must match buildWhereClause)
        if (!filter.category.isEmpty())
            bindString(stmt.get(), paramIndex++, filter.category);
        if (!filter.platform.isEmpty())
            bindString(stmt.get(), paramIndex++, filter.platform);
        if (!filter.author.isEmpty())
            bindString(stmt.get(), paramIndex++, "%" + filter.author + "%");
        if (filter.minRating > 0)
            bindDouble(stmt.get(), paramIndex++, filter.minRating);

        // Bind pagination parameters
        bindInt(stmt.get(), paramIndex++, filter.pageSize);
        bindInt(stmt.get(), paramIndex++, (filter.page - 1) * filter.pageSize);

        Vector<DatabaseExtension> extensions;
        while (sqlite3_step(stmt.get()) == SQLITE_ROW)
        {
            DatabaseExtension extension = buildExtensionFromRow(stmt.get());
            loadExtensionCategories(extension);
            loadExtensionPlatforms(extension);
            loadExtensionAssets(extension);
            loadExtensionTags(extension);
            extensions.append(extension);
        }

        return extensions;
    }

    int SqliteDatabase::getExtensionCount(const ExtensionFilter& filter)
    {
        std::lock_guard<std::mutex> lock(dbMutex);

        String sql = "SELECT COUNT(*) FROM extensions";
        String whereClause = buildWhereClause(filter);

        if (!whereClause.isEmpty())
            sql += " WHERE " + whereClause;

        auto stmt = prepareStatement(sql);
        if (!stmt)
            return 0;

        int paramIndex = 1;
        if (!filter.category.isEmpty())
            bindString(stmt.get(), paramIndex++, filter.category);
        if (!filter.platform.isEmpty())
            bindString(stmt.get(), paramIndex++, filter.platform);
        if (!filter.author.isEmpty())
            bindString(stmt.get(), paramIndex++, "%" + filter.author + "%");
        if (filter.minRating > 0)
            bindDouble(stmt.get(), paramIndex++, filter.minRating);

        if (sqlite3_step(stmt.get()) == SQLITE_ROW)
        {
            return sqlite3_column_int(stmt.get(), 0);
        }

        return 0;
    }

    Vector<String> SqliteDatabase::getCategories()
    {
        std::lock_guard<std::mutex> lock(dbMutex);

        const String sql = "SELECT DISTINCT category FROM extension_categories ORDER BY category";
        auto stmt = prepareStatement(sql);
        if (!stmt)
            return {};

        Vector<String> categories;
        while (sqlite3_step(stmt.get()) == SQLITE_ROW)
        {
            categories.append(getString(stmt.get(), 0));
        }

        return categories;
    }

    bool SqliteDatabase::insertCategory(String const& name, String const& displayName, String const& iconEmoji, String const& description)
    {
        std::lock_guard<std::mutex> lock(dbMutex);

        const String sql = "INSERT OR IGNORE INTO categories (name, display_name, icon_emoji, description) VALUES (?, ?, ?, ?)";
        auto stmt = prepareStatement(sql);
        if (!stmt)
            return false;

        bindString(stmt.get(), 1, name);
        bindString(stmt.get(), 2, displayName.isEmpty() ? name : displayName);
        bindString(stmt.get(), 3, iconEmoji);
        bindString(stmt.get(), 4, description);

        return executeStatement(stmt.get());
    }

    // Rating methods implementation
    bool SqliteDatabase::submitRating(const ExtensionRating& rating)
    {
        if (!db || rating.extensionId.isEmpty() || rating.rating < 1 || rating.rating > 5)
            return false;

        String userHash = rating.userHash;
        if (userHash.isEmpty())
        {
            auto now = std::chrono::system_clock::now();
            auto timestamp = std::chrono::duration_cast<std::chrono::microseconds>(now.time_since_epoch()).count();
            userHash = "user_" + StringUtilities::toString(timestamp) + "_" + rating.extensionId.substring(0, 8);
        }

        const char* sql = R"(
        INSERT INTO extension_ratings (extension_id, rating, user_hash, created_at)
        VALUES (?, ?, ?, CURRENT_TIMESTAMP)
        ON CONFLICT(extension_id, user_hash) DO UPDATE SET
            rating=excluded.rating,
            created_at=CURRENT_TIMESTAMP
    )";

        auto stmt = prepareStatement(sql);
        if (!stmt)
            return false;

        sqlite3_bind_text(stmt.get(), 1, rating.extensionId.asPointer(), -1, SQLITE_STATIC);
        sqlite3_bind_int(stmt.get(), 2, rating.rating);
        sqlite3_bind_text(stmt.get(), 3, userHash.asPointer(), -1, SQLITE_STATIC);

        bool success = executeStatement(stmt.get());

        if (success)
        {
            MOSAIC_LOG_INFO("SqliteDatabase", "Rating inserted successfully for extension: {}, rating: {}, user_hash: {}", rating.extensionId, rating.rating, userHash);

            // Update the extension's cached rating values
            bool cacheUpdateSuccess = updateExtensionRatingCache(rating.extensionId);
            MOSAIC_LOG_INFO("SqliteDatabase", "Cache update for extension {} after rating: {}", rating.extensionId, cacheUpdateSuccess ? "success" : "failed");
        }
        else
        {
            MOSAIC_LOG_ERROR("SqliteDatabase", "Failed to insert rating for extension: {}, rating: {}", rating.extensionId, rating.rating);
        }

        return success;
    }

    bool SqliteDatabase::updateRating(const ExtensionRating& rating)
    {
        return submitRating(rating);
    }

    bool SqliteDatabase::removeRating(String const& extensionId, String const& userHash)
    {
        if (!db || extensionId.isEmpty())
            return false;

        const char* sqlWithUser = R"(
        DELETE FROM extension_ratings
        WHERE extension_id = ? AND user_hash = ?
    )";
        const char* sqlLatest = R"(
        DELETE FROM extension_ratings
        WHERE rowid = (
            SELECT rowid FROM extension_ratings
            WHERE extension_id = ?
            ORDER BY created_at DESC
            LIMIT 1
        )
    )";

        auto stmt = prepareStatement(userHash.isEmpty() ? sqlLatest : sqlWithUser);
        if (!stmt)
            return false;

        sqlite3_bind_text(stmt.get(), 1, extensionId.asPointer(), -1, SQLITE_STATIC);
        if (!userHash.isEmpty())
        {
            sqlite3_bind_text(stmt.get(), 2, userHash.asPointer(), -1, SQLITE_STATIC);
        }

        bool success = executeStatement(stmt.get());

        if (success)
        {
            // Update the extension's cached rating values after deletion
            updateExtensionRatingCache(extensionId);
        }

        return success;
    }

    Vector<ExtensionRating> SqliteDatabase::getRatings(String const& extensionId, int page, int pageSize)
    {
        Vector<ExtensionRating> ratings;
        if (!db || extensionId.isEmpty())
            return ratings;

        const char* sql = R"(
        SELECT rating, user_hash, created_at 
        FROM extension_ratings 
        WHERE extension_id = ? 
        ORDER BY created_at DESC 
        LIMIT ? OFFSET ?
    )";

        auto stmt = prepareStatement(sql);
        if (!stmt)
            return ratings;

        sqlite3_bind_text(stmt.get(), 1, extensionId.asPointer(), -1, SQLITE_STATIC);
        sqlite3_bind_int(stmt.get(), 2, pageSize);
        sqlite3_bind_int(stmt.get(), 3, (page - 1) * pageSize);

        while (sqlite3_step(stmt.get()) == SQLITE_ROW)
        {
            ExtensionRating rating;
            rating.extensionId = extensionId;
            rating.rating = sqlite3_column_int(stmt.get(), 0);
            rating.userHash = reinterpret_cast<const char*>(sqlite3_column_text(stmt.get(), 1));
            rating.createdAt = reinterpret_cast<const char*>(sqlite3_column_text(stmt.get(), 2));
            ratings.append(rating);
        }

        return ratings;
    }

    double SqliteDatabase::calculateAverageRating(String const& extensionId)
    {
        if (!db || extensionId.isEmpty())
            return 0.0;

        const char* sql = "SELECT AVG(rating) FROM extension_ratings WHERE extension_id = ?";

        auto stmt = prepareStatement(sql);
        if (!stmt)
            return 0.0;

        sqlite3_bind_text(stmt.get(), 1, extensionId.asPointer(), -1, SQLITE_STATIC);

        if (sqlite3_step(stmt.get()) == SQLITE_ROW)
        {
            return sqlite3_column_double(stmt.get(), 0);
        }

        return 0.0;
    }

    int SqliteDatabase::getRatingCount(String const& extensionId)
    {
        if (!db || extensionId.isEmpty())
            return 0;

        const char* sql = "SELECT COUNT(*) FROM extension_ratings WHERE extension_id = ?";

        auto stmt = prepareStatement(sql);
        if (!stmt)
            return 0;

        sqlite3_bind_text(stmt.get(), 1, extensionId.asPointer(), -1, SQLITE_STATIC);

        if (sqlite3_step(stmt.get()) == SQLITE_ROW)
        {
            return sqlite3_column_int(stmt.get(), 0);
        }

        return 0;
    }

    bool SqliteDatabase::recordDownload(String const& extensionId, String const& version, String const& platform, String const& userHash, String const& ipAddress)
    {
        if (!db || extensionId.isEmpty() || version.isEmpty() || platform.isEmpty())
            return false;

        String effectiveUserHash = userHash;
        if (effectiveUserHash.isEmpty())
        {
            auto now = std::chrono::system_clock::now();
            auto timestamp = std::chrono::duration_cast<std::chrono::microseconds>(now.time_since_epoch()).count();
            effectiveUserHash = "user_" + StringUtilities::toString(timestamp) + "_" + extensionId.substring(0, 8);
        }

        const char* sql = R"(
        INSERT OR IGNORE INTO extension_downloads (extension_id, version, platform, user_hash, ip_address)
        VALUES (?, ?, ?, ?, ?)
    )";

        auto stmt = prepareStatement(sql);
        if (!stmt)
            return false;

        sqlite3_bind_text(stmt.get(), 1, extensionId.asPointer(), -1, SQLITE_STATIC);
        sqlite3_bind_text(stmt.get(), 2, version.asPointer(), -1, SQLITE_STATIC);
        sqlite3_bind_text(stmt.get(), 3, platform.asPointer(), -1, SQLITE_STATIC);
        sqlite3_bind_text(stmt.get(), 4, effectiveUserHash.asPointer(), -1, SQLITE_STATIC);
        sqlite3_bind_text(stmt.get(), 5, ipAddress.asPointer(), -1, SQLITE_STATIC);

        bool success = executeStatement(stmt.get());

        if (success)
        {
            // Update the extension's cached download count
            updateExtensionDownloadCache(extensionId);
        }

        return success;
    }

    bool SqliteDatabase::deleteUserData(String const& userHash)
    {
        if (!db || userHash.isEmpty())
            return false;

        std::lock_guard<std::mutex> lock(dbMutex);

        const char* delRatings = R"(
        DELETE FROM extension_ratings WHERE user_hash = ?
    )";
        const char* delDownloads = R"(
        DELETE FROM extension_downloads WHERE user_hash = ?
    )";

        auto stmt1 = prepareStatement(delRatings);
        if (!stmt1)
            return false;
        sqlite3_bind_text(stmt1.get(), 1, userHash.asPointer(), -1, SQLITE_STATIC);
        executeStatement(stmt1.get());

        auto stmt2 = prepareStatement(delDownloads);
        if (!stmt2)
            return false;
        sqlite3_bind_text(stmt2.get(), 1, userHash.asPointer(), -1, SQLITE_STATIC);
        executeStatement(stmt2.get());

        return true;
    }

    int SqliteDatabase::getDistinctDownloadUserCount()
    {
        if (!db)
            return 0;
        std::lock_guard<std::mutex> lock(dbMutex);
        const char* sql = "SELECT COUNT(DISTINCT user_hash) FROM extension_downloads WHERE user_hash IS NOT NULL AND user_hash <> ''";
        auto stmt = prepareStatement(sql);
        if (!stmt)
            return 0;
        if (sqlite3_step(stmt.get()) == SQLITE_ROW)
        {
            return sqlite3_column_int(stmt.get(), 0);
        }
        return 0;
    }

    int SqliteDatabase::getDistinctRatingUserCount()
    {
        if (!db)
            return 0;
        std::lock_guard<std::mutex> lock(dbMutex);
        const char* sql = "SELECT COUNT(DISTINCT user_hash) FROM extension_ratings WHERE user_hash IS NOT NULL AND user_hash <> ''";
        auto stmt = prepareStatement(sql);
        if (!stmt)
            return 0;
        if (sqlite3_step(stmt.get()) == SQLITE_ROW)
        {
            return sqlite3_column_int(stmt.get(), 0);
        }
        return 0;
    }

    int SqliteDatabase::getTotalRatingsCount()
    {
        if (!db)
            return 0;
        std::lock_guard<std::mutex> lock(dbMutex);
        const char* sql = "SELECT COUNT(*) FROM extension_ratings";
        auto stmt = prepareStatement(sql);
        if (!stmt)
            return 0;
        if (sqlite3_step(stmt.get()) == SQLITE_ROW)
        {
            return sqlite3_column_int(stmt.get(), 0);
        }
        return 0;
    }

    bool SqliteDatabase::createUser(const UserAccount& user)
    {
        if (!db || user.email.isEmpty())
            return false;
        std::lock_guard<std::mutex> lock(dbMutex);
        const char* sql = R"(
        INSERT INTO users (id, username, name, email, password_hash, password_needs_reset, verified, verify_token, is_admin)
        VALUES (?, ?, ?, ?, ?, 0, ?, ?, 0)
    )";
        auto stmt = prepareStatement(sql);
        if (!stmt)
            return false;
        bindString(stmt.get(), 1, user.id);
        bindString(stmt.get(), 2, user.username);
        bindString(stmt.get(), 3, user.name);
        bindString(stmt.get(), 4, user.email);
        bindString(stmt.get(), 5, user.passwordHash);
        bindInt(stmt.get(), 6, user.verified ? 1 : 0);
        bindString(stmt.get(), 7, user.verifyToken);
        return executeStatement(stmt.get());
    }

    bool SqliteDatabase::usernameExists(String const& username)
    {
        if (!db)
            return false;
        std::lock_guard<std::mutex> lock(dbMutex);
        const char* sql = "SELECT 1 FROM users WHERE username = ? LIMIT 1";
        auto stmt = prepareStatement(sql);
        if (!stmt)
            return false;
        sqlite3_bind_text(stmt.get(), 1, username.asPointer(), -1, SQLITE_STATIC);
        return sqlite3_step(stmt.get()) == SQLITE_ROW;
    }

    bool SqliteDatabase::emailExists(String const& email)
    {
        if (!db || email.isEmpty())
            return false;
        std::lock_guard<std::mutex> lock(dbMutex);
        const char* sql = "SELECT 1 FROM users WHERE email = ? LIMIT 1";
        auto stmt = prepareStatement(sql);
        if (!stmt)
            return false;
        sqlite3_bind_text(stmt.get(), 1, email.asPointer(), -1, SQLITE_STATIC);
        int rc = sqlite3_step(stmt.get());
        return rc == SQLITE_ROW;
    }

    Optional<UserAccount> SqliteDatabase::getUserByEmail(String const& email)
    {
        if (!db || email.isEmpty())
            return std::nullopt;
        std::lock_guard<std::mutex> lock(dbMutex);
        const char* sql = "SELECT id, username, name, email, password_hash, password_needs_reset, verified, verify_token, created_at, is_admin FROM users WHERE email = ?";
        auto stmt = prepareStatement(sql);
        if (!stmt)
            return std::nullopt;
        sqlite3_bind_text(stmt.get(), 1, email.asPointer(), -1, SQLITE_STATIC);
        if (sqlite3_step(stmt.get()) == SQLITE_ROW)
        {
            UserAccount u;
            u.id = getString(stmt.get(), 0);
            u.username = getString(stmt.get(), 1);
            u.name = getString(stmt.get(), 2);
            u.email = getString(stmt.get(), 3);
            u.passwordHash = getString(stmt.get(), 4);
            u.passwordNeedsReset = getInt(stmt.get(), 5) != 0;
            u.verified = getInt(stmt.get(), 6) != 0;
            u.verifyToken = getString(stmt.get(), 7);
            u.createdAt = getString(stmt.get(), 8);
            u.isAdmin = getInt(stmt.get(), 9) != 0;
            return u;
        }
        return std::nullopt;
    }

    Optional<UserAccount> SqliteDatabase::getUserByUsername(String const& username)
    {
        if (!db || username.isEmpty())
            return std::nullopt;
        std::lock_guard<std::mutex> lock(dbMutex);
        const char* sql = "SELECT id, username, name, email, password_hash, password_needs_reset, verified, verify_token, created_at, is_admin FROM users WHERE username = ? LIMIT 1";
        auto stmt = prepareStatement(sql);
        if (!stmt)
            return std::nullopt;
        sqlite3_bind_text(stmt.get(), 1, username.asPointer(), -1, SQLITE_STATIC);
        if (sqlite3_step(stmt.get()) == SQLITE_ROW)
        {
            UserAccount u;
            u.id = getString(stmt.get(), 0);
            u.username = getString(stmt.get(), 1);
            u.name = getString(stmt.get(), 2);
            u.email = getString(stmt.get(), 3);
            u.passwordHash = getString(stmt.get(), 4);
            u.passwordNeedsReset = getInt(stmt.get(), 5) != 0;
            u.verified = getInt(stmt.get(), 6) != 0;
            u.verifyToken = getString(stmt.get(), 7);
            u.createdAt = getString(stmt.get(), 8);
            u.isAdmin = getInt(stmt.get(), 9) != 0;
            return u;
        }
        return std::nullopt;
    }

    bool SqliteDatabase::updateVerifyTokenByEmail(String const& email, String const& token)
    {
        if (!db || email.isEmpty())
            return false;
        std::lock_guard<std::mutex> lock(dbMutex);
        const char* sql = "UPDATE users SET verify_token = ?, created_at = CURRENT_TIMESTAMP WHERE email = ? AND verified = 0";
        auto stmt = prepareStatement(sql);
        if (!stmt)
            return false;
        sqlite3_bind_text(stmt.get(), 1, token.asPointer(), -1, SQLITE_STATIC);
        sqlite3_bind_text(stmt.get(), 2, email.asPointer(), -1, SQLITE_STATIC);
        if (!executeStatement(stmt.get()))
            return false;
        return sqlite3_changes(db) > 0;
    }

    bool SqliteDatabase::deleteUnverifiedUserByUsernameOlderThan(String const& username, int seconds)
    {
        if (!db || username.isEmpty())
            return false;
        std::lock_guard<std::mutex> lock(dbMutex);
        const char* sql = R"(
        DELETE FROM users
        WHERE username = ? AND verified = 0 AND created_at < datetime('now', printf('-%d seconds', ?))
    )";
        auto stmt = prepareStatement(sql);
        if (!stmt)
            return false;
        sqlite3_bind_text(stmt.get(), 1, username.asPointer(), -1, SQLITE_STATIC);
        sqlite3_bind_int(stmt.get(), 2, seconds);
        if (!executeStatement(stmt.get()))
            return false;
        return sqlite3_changes(db) > 0;
    }

    bool SqliteDatabase::verifyUserByToken(String const& token)
    {
        if (!db || token.isEmpty())
            return false;
        std::lock_guard<std::mutex> lock(dbMutex);
        const char* sql = R"(
        UPDATE users SET verified = 1, verify_token = NULL WHERE verify_token = ?
    )";
        auto stmt = prepareStatement(sql);
        if (!stmt)
            return false;
        sqlite3_bind_text(stmt.get(), 1, token.asPointer(), -1, SQLITE_STATIC);
        if (!executeStatement(stmt.get()))
            return false;
        // Only report success if a row was actually updated (token existed)
        return sqlite3_changes(db) > 0;
    }

    Optional<UserAccount> SqliteDatabase::getUserByVerifyToken(String const& token)
    {
        if (!db || token.isEmpty())
            return std::nullopt;

        std::lock_guard<std::mutex> lock(dbMutex);
        const char* sql = R"(
        SELECT id, username, name, email, password_hash, password_needs_reset, verified, verify_token, created_at, is_admin
        FROM users WHERE verify_token = ? LIMIT 1
    )";

        auto stmt = prepareStatement(sql);
        if (!stmt)
            return std::nullopt;

        sqlite3_bind_text(stmt.get(), 1, token.asPointer(), -1, SQLITE_STATIC);
        if (sqlite3_step(stmt.get()) == SQLITE_ROW)
        {
            UserAccount user;
            user.id = getString(stmt.get(), 0);
            user.username = getString(stmt.get(), 1);
            user.name = getString(stmt.get(), 2);
            user.email = getString(stmt.get(), 3);
            user.passwordHash = getString(stmt.get(), 4);
            user.passwordNeedsReset = getInt(stmt.get(), 5) != 0;
            user.verified = getInt(stmt.get(), 6) != 0;
            user.verifyToken = getString(stmt.get(), 7);
            user.createdAt = getString(stmt.get(), 8);
            user.isAdmin = getInt(stmt.get(), 9) != 0;
            return user;
        }
        return std::nullopt;
    }

    Vector<UserAccount> SqliteDatabase::getUsers()
    {
        Vector<UserAccount> users;
        if (!db)
            return users;
        std::lock_guard<std::mutex> lock(dbMutex);
        const char* sql = "SELECT id, username, name, email, password_hash, password_needs_reset, verified, verify_token, created_at, is_admin FROM users ORDER BY created_at DESC";
        auto stmt = prepareStatement(sql);
        if (!stmt)
            return users;
        while (sqlite3_step(stmt.get()) == SQLITE_ROW)
        {
            UserAccount u;
            u.id = getString(stmt.get(), 0);
            u.username = getString(stmt.get(), 1);
            u.name = getString(stmt.get(), 2);
            u.email = getString(stmt.get(), 3);
            u.passwordHash = getString(stmt.get(), 4);
            u.passwordNeedsReset = getInt(stmt.get(), 5) != 0;
            u.verified = getInt(stmt.get(), 6) != 0;
            u.verifyToken = getString(stmt.get(), 7);
            u.createdAt = getString(stmt.get(), 8);
            u.isAdmin = getInt(stmt.get(), 9) != 0;
            users.append(std::move(u));
        }
        return users;
    }

    bool SqliteDatabase::deleteUserByEmail(String const& email)
    {
        if (!db || email.isEmpty())
            return false;
        std::lock_guard<std::mutex> lock(dbMutex);
        const char* sql = "DELETE FROM users WHERE email = ?";
        auto stmt = prepareStatement(sql);
        if (!stmt)
            return false;
        sqlite3_bind_text(stmt.get(), 1, email.asPointer(), -1, SQLITE_STATIC);
        return executeStatement(stmt.get());
    }

    bool SqliteDatabase::updateUserPasswordByEmail(String const& email, String const& newPassword)
    {
        if (!db || email.isEmpty())
            return false;
        std::lock_guard<std::mutex> lock(dbMutex);
        const char* sql = "UPDATE users SET password_hash = ? WHERE email = ?";
        auto stmt = prepareStatement(sql);
        if (!stmt)
            return false;
        sqlite3_bind_text(stmt.get(), 1, newPassword.asPointer(), -1, SQLITE_STATIC);
        sqlite3_bind_text(stmt.get(), 2, email.asPointer(), -1, SQLITE_STATIC);
        return executeStatement(stmt.get());
    }

    bool SqliteDatabase::updateUserUsernameByEmail(String const& email, String const& newUsername)
    {
        if (!db || email.isEmpty() || newUsername.isEmpty())
            return false;
        std::lock_guard<std::mutex> lock(dbMutex);
        const char* sql = "UPDATE users SET username = ? WHERE email = ?";
        auto stmt = prepareStatement(sql);
        if (!stmt)
            return false;
        sqlite3_bind_text(stmt.get(), 1, newUsername.asPointer(), -1, SQLITE_STATIC);
        sqlite3_bind_text(stmt.get(), 2, email.asPointer(), -1, SQLITE_STATIC);
        return executeStatement(stmt.get());
    }

    bool SqliteDatabase::updateUserNameByEmail(String const& email, String const& newName)
    {
        if (!db || email.isEmpty())
            return false;
        std::lock_guard<std::mutex> lock(dbMutex);
        const char* sql = "UPDATE users SET name = ? WHERE email = ?";
        auto stmt = prepareStatement(sql);
        if (!stmt)
            return false;
        sqlite3_bind_text(stmt.get(), 1, newName.asPointer(), -1, SQLITE_STATIC);
        sqlite3_bind_text(stmt.get(), 2, email.asPointer(), -1, SQLITE_STATIC);
        return executeStatement(stmt.get());
    }

    bool SqliteDatabase::updateUserEmail(String const& email, String const& newEmail)
    {
        if (!db || email.isEmpty() || newEmail.isEmpty())
            return false;
        std::lock_guard<std::mutex> lock(dbMutex);
        const char* sql = "UPDATE users SET email = ? WHERE email = ?";
        auto stmt = prepareStatement(sql);
        if (!stmt)
            return false;
        sqlite3_bind_text(stmt.get(), 1, newEmail.asPointer(), -1, SQLITE_STATIC);
        sqlite3_bind_text(stmt.get(), 2, email.asPointer(), -1, SQLITE_STATIC);
        return executeStatement(stmt.get());
    }

    bool SqliteDatabase::updateUserVerifiedByEmail(String const& email, bool verified)
    {
        if (!db || email.isEmpty())
            return false;
        std::lock_guard<std::mutex> lock(dbMutex);
        const char* sql = "UPDATE users SET verified = ? WHERE email = ?";
        auto stmt = prepareStatement(sql);
        if (!stmt)
            return false;
        bindInt(stmt.get(), 1, verified ? 1 : 0);
        sqlite3_bind_text(stmt.get(), 2, email.asPointer(), -1, SQLITE_STATIC);
        return executeStatement(stmt.get());
    }

    bool SqliteDatabase::updateUserPasswordNeedsResetByEmail(String const& email, bool needsReset)
    {
        if (!db || email.isEmpty())
            return false;
        std::lock_guard<std::mutex> lock(dbMutex);
        const char* sql = "UPDATE users SET password_needs_reset = ? WHERE email = ?";
        auto stmt = prepareStatement(sql);
        if (!stmt)
            return false;
        bindInt(stmt.get(), 1, needsReset ? 1 : 0);
        sqlite3_bind_text(stmt.get(), 2, email.asPointer(), -1, SQLITE_STATIC);
        return executeStatement(stmt.get());
    }

    bool SqliteDatabase::setUserAdminByEmail(String const& email, bool isAdmin)
    {
        if (!db || email.isEmpty())
            return false;
        std::lock_guard<std::mutex> lock(dbMutex);
        const char* sql = "UPDATE users SET is_admin = ? WHERE email = ?";
        auto stmt = prepareStatement(sql);
        if (!stmt)
            return false;
        bindInt(stmt.get(), 1, isAdmin ? 1 : 0);
        sqlite3_bind_text(stmt.get(), 2, email.asPointer(), -1, SQLITE_STATIC);
        return executeStatement(stmt.get());
    }

    Vector<String> SqliteDatabase::getExtensionAssetNames(String const& extensionId)
    {
        Vector<String> names;
        if (!db || extensionId.isEmpty())
            return names;
        std::lock_guard<std::mutex> lock(dbMutex);
        const char* sql = "SELECT asset_name FROM extension_assets WHERE extension_id = ? AND asset_type = 'image' ORDER BY created_at DESC";
        auto stmt = prepareStatement(sql);
        if (!stmt)
            return names;
        sqlite3_bind_text(stmt.get(), 1, extensionId.asPointer(), -1, SQLITE_STATIC);
        while (sqlite3_step(stmt.get()) == SQLITE_ROW)
        {
            names.append(getString(stmt.get(), 0));
        }
        return names;
    }

    bool SqliteDatabase::insertExtensionAsset(String const& extensionId, String const& assetName)
    {
        if (!db || extensionId.isEmpty() || assetName.isEmpty())
            return false;
        std::lock_guard<std::mutex> lock(dbMutex);
        const char* sql = "INSERT OR IGNORE INTO extension_assets (extension_id, asset_type, asset_path, asset_name) VALUES (?, 'image', ?, ?)";
        auto stmt = prepareStatement(sql);
        if (!stmt)
            return false;
        bindString(stmt.get(), 1, extensionId);
        bindString(stmt.get(), 2, "/images/" + extensionId + "/" + assetName);
        bindString(stmt.get(), 3, assetName);
        return executeStatement(stmt.get());
    }

    bool SqliteDatabase::deleteExtensionAsset(String const& extensionId, String const& assetName)
    {
        if (!db || extensionId.isEmpty() || assetName.isEmpty())
            return false;
        std::lock_guard<std::mutex> lock(dbMutex);
        const char* sql = "DELETE FROM extension_assets WHERE extension_id = ? AND asset_type = 'image' AND asset_name = ?";
        auto stmt = prepareStatement(sql);
        if (!stmt)
            return false;
        bindString(stmt.get(), 1, extensionId);
        bindString(stmt.get(), 2, assetName);
        return executeStatement(stmt.get());
    }

    bool SqliteDatabase::setExtensionIcon(String const& extensionId, String const& iconName)
    {
        if (!db || extensionId.isEmpty())
            return false;
        std::lock_guard<std::mutex> lock(dbMutex);
        const char* sql = "UPDATE extensions SET icon = ? WHERE id = ?";
        auto stmt = prepareStatement(sql);
        if (!stmt)
            return false;
        bindString(stmt.get(), 1, iconName);
        bindString(stmt.get(), 2, extensionId);
        return executeStatement(stmt.get());
    }

    bool SqliteDatabase::resetExtensionDownloads(String const& extensionId)
    {
        if (!db || extensionId.isEmpty())
            return false;
        std::lock_guard<std::mutex> lock(dbMutex);
        const char* sql1 = "DELETE FROM extension_downloads WHERE extension_id = ?";
        auto stmt1 = prepareStatement(sql1);
        if (!stmt1)
            return false;
        bindString(stmt1.get(), 1, extensionId);
        if (!executeStatement(stmt1.get()))
            return false;
        const char* sql2 = "UPDATE extensions SET download_count = 0 WHERE id = ?";
        auto stmt2 = prepareStatement(sql2);
        if (!stmt2)
            return false;
        bindString(stmt2.get(), 1, extensionId);
        return executeStatement(stmt2.get());
    }

    bool SqliteDatabase::resetExtensionRatings(String const& extensionId)
    {
        if (!db || extensionId.isEmpty())
            return false;
        std::lock_guard<std::mutex> lock(dbMutex);
        const char* sql1 = "DELETE FROM extension_ratings WHERE extension_id = ?";
        auto stmt1 = prepareStatement(sql1);
        if (!stmt1)
            return false;
        bindString(stmt1.get(), 1, extensionId);
        if (!executeStatement(stmt1.get()))
            return false;
        const char* sql2 = "UPDATE extensions SET rating_average = 0.0, rating_count = 0 WHERE id = ?";
        auto stmt2 = prepareStatement(sql2);
        if (!stmt2)
            return false;
        bindString(stmt2.get(), 1, extensionId);
        return executeStatement(stmt2.get());
    }

    int SqliteDatabase::getDownloadCount(String const& extensionId)
    {
        if (!db || extensionId.isEmpty())
            return 0;

        const char* sql = "SELECT COUNT(*) FROM extension_downloads WHERE extension_id = ?";

        auto stmt = prepareStatement(sql);
        if (!stmt)
            return 0;

        sqlite3_bind_text(stmt.get(), 1, extensionId.asPointer(), -1, SQLITE_STATIC);

        if (sqlite3_step(stmt.get()) == SQLITE_ROW)
        {
            return sqlite3_column_int(stmt.get(), 0);
        }

        return 0;
    }

    SortedMap<String, int> SqliteDatabase::getDownloadStats(String const& extensionId)
    {
        SortedMap<String, int> stats;
        if (!db || extensionId.isEmpty())
            return stats;

        // Get downloads by platform
        const char* sql = R"(
        SELECT platform, COUNT(*) 
        FROM extension_downloads 
        WHERE extension_id = ? 
        GROUP BY platform
    )";

        auto stmt = prepareStatement(sql);
        if (!stmt)
            return stats;

        sqlite3_bind_text(stmt.get(), 1, extensionId.asPointer(), -1, SQLITE_STATIC);

        while (sqlite3_step(stmt.get()) == SQLITE_ROW)
        {
            String platform = reinterpret_cast<const char*>(sqlite3_column_text(stmt.get(), 0));
            int count = sqlite3_column_int(stmt.get(), 1);
            stats[platform] = count;
        }

        return stats;
    }

    // Removed unused search and maintenance stubs in simplified schema

    bool SqliteDatabase::updateExtensionRatingCache(String const& extensionId)
    {
        if (!db || extensionId.isEmpty())
            return false;

        // Calculate new average rating and count
        double avgRating = calculateAverageRating(extensionId);
        int ratingCount = getRatingCount(extensionId);

        MOSAIC_LOG_INFO("SqliteDatabase", "Updating rating cache for extension {}: avg={:.2f}, count={}", extensionId.asPointer(), avgRating, ratingCount);

        // Update the extensions table
        const char* sql = R"(
        UPDATE extensions 
        SET rating_average = ?, rating_count = ? 
        WHERE id = ?
    )";

        auto stmt = prepareStatement(sql);
        if (!stmt)
        {
            MOSAIC_LOG_ERROR("SqliteDatabase", "Failed to prepare UPDATE statement for rating cache");
            return false;
        }

        sqlite3_bind_double(stmt.get(), 1, avgRating);
        sqlite3_bind_int(stmt.get(), 2, ratingCount);
        sqlite3_bind_text(stmt.get(), 3, extensionId.asPointer(), -1, SQLITE_STATIC);

        bool success = executeStatement(stmt.get());

        if (success)
        {
            // Check how many rows were actually updated
            int rowsChanged = sqlite3_changes(db);
            if (rowsChanged == 0)
            {
                MOSAIC_LOG_WARNING("SqliteDatabase", "Rating cache update succeeded but no rows changed - extension '{}' might not exist in extensions table", extensionId);
            }
            else
            {
                MOSAIC_LOG_INFO("SqliteDatabase", "Rating cache updated successfully for extension: {} ({} rows affected)", extensionId.asPointer(), rowsChanged);
            }
        }
        else
        {
            MOSAIC_LOG_ERROR("SqliteDatabase", "Failed to execute UPDATE for rating cache on extension: {}", extensionId);
        }

        return success;
    }

    bool SqliteDatabase::updateExtensionDownloadCache(String const& extensionId)
    {
        if (!db || extensionId.isEmpty())
            return false;

        // Calculate new download count
        int downloadCount = getDownloadCount(extensionId);

        // Update the extensions table
        const char* sql = R"(
        UPDATE extensions 
        SET download_count = ? 
        WHERE id = ?
    )";

        auto stmt = prepareStatement(sql);
        if (!stmt)
            return false;

        sqlite3_bind_int(stmt.get(), 1, downloadCount);
        sqlite3_bind_text(stmt.get(), 2, extensionId.asPointer(), -1, SQLITE_STATIC);

        return executeStatement(stmt.get());
    }

    bool SqliteDatabase::beginTransaction()
    {
        return sqlite3_exec(db, "BEGIN TRANSACTION", nullptr, nullptr, nullptr) == SQLITE_OK;
    }
    bool SqliteDatabase::commitTransaction()
    {
        return sqlite3_exec(db, "COMMIT", nullptr, nullptr, nullptr) == SQLITE_OK;
    }
    bool SqliteDatabase::rollbackTransaction()
    {
        return sqlite3_exec(db, "ROLLBACK", nullptr, nullptr, nullptr) == SQLITE_OK;
    }

    // Helper methods
    std::unique_ptr<sqlite3_stmt, void (*)(sqlite3_stmt*)> SqliteDatabase::prepareStatement(String const& sql)
    {
        sqlite3_stmt* stmt = nullptr;
        int result = sqlite3_prepare_v2(db, sql.asPointer(), -1, &stmt, nullptr);

        if (result != SQLITE_OK)
        {
            logError("prepareStatement");
            return {nullptr, [](sqlite3_stmt*)
                    {
                    }};
        }

        return {stmt, [](sqlite3_stmt* s)
                {
                    sqlite3_finalize(s);
                }};
    }

    bool SqliteDatabase::executeStatement(sqlite3_stmt* stmt)
    {
        int result = sqlite3_step(stmt);
        return result == SQLITE_DONE || result == SQLITE_ROW;
    }

    String SqliteDatabase::buildWhereClause(const ExtensionFilter& filter)
    {
        Vector<String> conditions;

        if (!filter.category.isEmpty())
            conditions.append("id IN (SELECT extension_id FROM extension_categories WHERE category = ?)");

        if (!filter.platform.isEmpty())
            conditions.append("id IN (SELECT extension_id FROM extension_platforms WHERE platform = ?)");

        if (!filter.author.isEmpty())
            conditions.append("LOWER(author) LIKE LOWER(?)");

        // featuredOnly removed from simplified schema
        if (false) // Always false since we removed featured functionality
            conditions.append("is_featured = 1");

        if (filter.minRating > 0)
            conditions.append("rating_average >= ?");

        if (conditions.isEmpty())
            return "";

        std::ostringstream stream;
        for (size_t i = 0; i < conditions.getCount(); ++i)
        {
            if (i > 0)
                stream << " AND ";
            stream << conditions[i];
        }

        return stream.str();
    }

    String SqliteDatabase::buildOrderByClause(const ExtensionFilter& filter)
    {
        String orderBy = " ORDER BY ";

        if (filter.sortBy == "name")
            orderBy += "name";
        else if (filter.sortBy == "rating")
            orderBy += "rating_average";
        else if (filter.sortBy == "downloads")
            orderBy += "download_count";
        else if (filter.sortBy == "updated")
            orderBy += "updated_at";
        else
            orderBy += "name";

        orderBy += filter.ascending ? " ASC" : " DESC";
        return orderBy;
    }

    void SqliteDatabase::bindString(sqlite3_stmt* stmt, int index, String const& value)
    {
        sqlite3_bind_text(stmt, index, value.asPointer(), -1, SQLITE_TRANSIENT);
    }

    void SqliteDatabase::bindInt(sqlite3_stmt* stmt, int index, int value)
    {
        sqlite3_bind_int(stmt, index, value);
    }

    void SqliteDatabase::bindDouble(sqlite3_stmt* stmt, int index, double value)
    {
        sqlite3_bind_double(stmt, index, value);
    }

    void SqliteDatabase::bindBool(sqlite3_stmt* stmt, int index, bool value)
    {
        sqlite3_bind_int(stmt, index, value ? 1 : 0);
    }

    String SqliteDatabase::getString(sqlite3_stmt* stmt, int index)
    {
        const char* text = reinterpret_cast<const char*>(sqlite3_column_text(stmt, index));
        return text ? String(text) : String();
    }

    int SqliteDatabase::getInt(sqlite3_stmt* stmt, int index)
    {
        return sqlite3_column_int(stmt, index);
    }

    double SqliteDatabase::getDouble(sqlite3_stmt* stmt, int index)
    {
        return sqlite3_column_double(stmt, index);
    }

    bool SqliteDatabase::getBool(sqlite3_stmt* stmt, int index)
    {
        return sqlite3_column_int(stmt, index) != 0;
    }

    DatabaseExtension SqliteDatabase::buildExtensionFromRow(sqlite3_stmt* stmt)
    {
        DatabaseExtension extension;

        // Map columns to fields based on table schema
        extension.id = getString(stmt, 0);                             // id (DB primary key)
        extension.name = getString(stmt, 1);                           // name (identifier)
        extension.title = getString(stmt, 2);                          // title (display)
        extension.version = getString(stmt, 3);                        // version
        extension.description = getString(stmt, 4);                    // description
        extension.author = getString(stmt, 5);                         // author
        extension.icon = getString(stmt, 6);                           // icon
        extension.createdAt = getString(stmt, 7);                      // created_at
        extension.updatedAt = getString(stmt, 8);                      // updated_at
        extension.downloadCount = getInt(stmt, 9);                     // download_count
        extension.ratingAverage = getDouble(stmt, 10);                 // rating_average
        extension.ratingCount = getInt(stmt, 11);                      // rating_count
        extension.packageSize = static_cast<size_t>(getInt(stmt, 12)); // package_size

        return extension;
    }

    void SqliteDatabase::loadExtensionCategories(DatabaseExtension& extension)
    {
        const String sql = "SELECT category FROM extension_categories WHERE extension_id = ?";
        auto stmt = prepareStatement(sql);
        bindString(stmt.get(), 1, extension.name);

        while (sqlite3_step(stmt.get()) == SQLITE_ROW)
        {
            extension.categories.append(getString(stmt.get(), 0));
        }
    }

    void SqliteDatabase::loadExtensionPlatforms(DatabaseExtension& extension)
    {
        const String sql = "SELECT platform FROM extension_platforms WHERE extension_id = ?";
        auto stmt = prepareStatement(sql);
        bindString(stmt.get(), 1, extension.name);

        while (sqlite3_step(stmt.get()) == SQLITE_ROW)
        {
            extension.platforms.append(getString(stmt.get(), 0));
        }
    }

    void SqliteDatabase::loadExtensionAssets(DatabaseExtension& extension)
    {
        const String sql = "SELECT asset_type, asset_path FROM extension_assets WHERE extension_id = ?";
        auto stmt = prepareStatement(sql);
        if (!stmt)
            return;

        bindString(stmt.get(), 1, extension.id);

        while (sqlite3_step(stmt.get()) == SQLITE_ROW)
        {
            String assetType = getString(stmt.get(), 0);
            String assetPath = getString(stmt.get(), 1);

            if (assetType == "image")
            {
                extension.images.append(assetPath);
            }
        }
    }

    void SqliteDatabase::loadExtensionTags(DatabaseExtension& extension)
    {
        const String sql = "SELECT tag FROM extension_tags WHERE extension_id = ?";
        auto stmt = prepareStatement(sql);
        bindString(stmt.get(), 1, extension.id);

        while (sqlite3_step(stmt.get()) == SQLITE_ROW)
        {
            extension.tags.append(getString(stmt.get(), 0));
        }
    }

    String SqliteDatabase::getCreateTablesSQL()
    {
        return R"(
        CREATE TABLE IF NOT EXISTS extensions (
            id TEXT PRIMARY KEY,
            name TEXT NOT NULL,
            title TEXT,
            version TEXT NOT NULL,
            description TEXT,
            author TEXT,
            icon TEXT,
            created_at DATETIME DEFAULT CURRENT_TIMESTAMP,
            updated_at DATETIME DEFAULT CURRENT_TIMESTAMP,
            download_count INTEGER DEFAULT 0,
            rating_average REAL DEFAULT 0.0,
            rating_count INTEGER DEFAULT 0,
            package_size INTEGER DEFAULT 0
        );

        CREATE TABLE IF NOT EXISTS extension_categories (
            extension_id TEXT,
            category TEXT,
            PRIMARY KEY (extension_id, category),
            FOREIGN KEY (extension_id) REFERENCES extensions(id) ON DELETE CASCADE
        );

        CREATE TABLE IF NOT EXISTS extension_platforms (
            extension_id TEXT,
            platform TEXT,
            package_path TEXT,
            PRIMARY KEY (extension_id, platform),
            FOREIGN KEY (extension_id) REFERENCES extensions(id) ON DELETE CASCADE
        );

        CREATE TABLE IF NOT EXISTS categories (
            name TEXT PRIMARY KEY,
            display_name TEXT,
            icon_emoji TEXT,
            description TEXT
        );

        CREATE TABLE IF NOT EXISTS extension_assets (
            extension_id TEXT,
            asset_type TEXT,
            asset_path TEXT,
            asset_name TEXT,
            created_at DATETIME DEFAULT CURRENT_TIMESTAMP,
            PRIMARY KEY (extension_id, asset_type, asset_name),
            FOREIGN KEY (extension_id) REFERENCES extensions(id) ON DELETE CASCADE
        );

        CREATE TABLE IF NOT EXISTS extension_tags (
            extension_id TEXT,
            tag TEXT,
            PRIMARY KEY (extension_id, tag),
            FOREIGN KEY (extension_id) REFERENCES extensions(id) ON DELETE CASCADE
        );

        CREATE TABLE IF NOT EXISTS extension_ratings (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            extension_id TEXT NOT NULL,
            rating INTEGER NOT NULL CHECK (rating >= 1 AND rating <= 5),
            user_hash TEXT NOT NULL,
            created_at DATETIME DEFAULT CURRENT_TIMESTAMP,
            FOREIGN KEY (extension_id) REFERENCES extensions(id) ON DELETE CASCADE,
            UNIQUE(extension_id, user_hash) -- Prevent duplicate ratings from same user
        );

        CREATE TABLE IF NOT EXISTS extension_downloads (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            extension_id TEXT NOT NULL,
            version TEXT NOT NULL,
            platform TEXT NOT NULL,
            user_hash TEXT,
            ip_address TEXT,
            created_at DATETIME DEFAULT CURRENT_TIMESTAMP,
            FOREIGN KEY (extension_id) REFERENCES extensions(id) ON DELETE CASCADE
        );

        CREATE TABLE IF NOT EXISTS users (
            id TEXT PRIMARY KEY,
            username TEXT NOT NULL,
            name TEXT,
            email TEXT UNIQUE NOT NULL,
            password_hash TEXT NOT NULL,
            password_needs_reset INTEGER DEFAULT 0,
            verified INTEGER DEFAULT 0,
            verify_token TEXT,
            created_at DATETIME DEFAULT CURRENT_TIMESTAMP,
            is_admin INTEGER DEFAULT 0
        );
    )";
    }

    String SqliteDatabase::getCreateIndexesSQL()
    {
        return R"(
        CREATE INDEX IF NOT EXISTS idx_extensions_author ON extensions(author);
        CREATE INDEX IF NOT EXISTS idx_extensions_rating ON extensions(rating_average DESC);
        CREATE INDEX IF NOT EXISTS idx_extensions_downloads ON extensions(download_count DESC);
        CREATE INDEX IF NOT EXISTS idx_extensions_updated ON extensions(updated_at DESC);
        CREATE INDEX IF NOT EXISTS idx_extension_categories_category ON extension_categories(category);
        CREATE UNIQUE INDEX IF NOT EXISTS idx_extension_downloads_unique_user2
            ON extension_downloads(extension_id, user_hash);
    )";
    }

    String SqliteDatabase::getCreateTriggersSQL()
    {
        return "";
    }

    void SqliteDatabase::logError(String const& operation) const
    {
        if (db)
        {
            MOSAIC_LOG_ERROR("SqliteDatabase", "{}: {}", operation, sqlite3_errmsg(db));
        }
    }

    String SqliteDatabase::getLastError() const
    {
        return db ? sqlite3_errmsg(db) : "Database not opened";
    }

    Vector<DatabaseExtension> SqliteDatabase::getUserRatedExtensions(String const& userHash)
    {
        Vector<DatabaseExtension> result;
        if (!db || userHash.isEmpty())
            return result;

        std::lock_guard<std::mutex> lock(dbMutex);
        const char* sql = R"(
        SELECT e.id, e.name, e.title, e.version, e.description, e.author, e.icon,
               e.created_at, e.updated_at, e.download_count, e.rating_average, e.rating_count, e.package_size
        FROM extensions e
        JOIN extension_ratings r ON r.extension_id = e.id
        WHERE r.user_hash = ?
        GROUP BY e.id
        ORDER BY MAX(r.created_at) DESC
    )";

        auto stmt = prepareStatement(sql);
        if (!stmt)
            return result;

        sqlite3_bind_text(stmt.get(), 1, userHash.asPointer(), -1, SQLITE_STATIC);
        while (sqlite3_step(stmt.get()) == SQLITE_ROW)
        {
            DatabaseExtension ext;
            ext.id = getString(stmt.get(), 0);
            ext.name = getString(stmt.get(), 1);
            ext.title = getString(stmt.get(), 2);
            ext.version = getString(stmt.get(), 3);
            ext.description = getString(stmt.get(), 4);
            ext.author = getString(stmt.get(), 5);
            ext.icon = getString(stmt.get(), 6);
            ext.createdAt = getString(stmt.get(), 7);
            ext.updatedAt = getString(stmt.get(), 8);
            ext.downloadCount = getInt(stmt.get(), 9);
            ext.ratingAverage = getDouble(stmt.get(), 10);
            ext.ratingCount = getInt(stmt.get(), 11);
            ext.packageSize = static_cast<size_t>(getInt(stmt.get(), 12));
            result.append(std::move(ext));
        }
        return result;
    }

    Vector<DatabaseExtension> SqliteDatabase::getUserDownloadedExtensions(String const& userHash)
    {
        Vector<DatabaseExtension> result;
        if (!db || userHash.isEmpty())
            return result;

        std::lock_guard<std::mutex> lock(dbMutex);
        const char* sql = R"(
        SELECT e.id, e.name, e.title, e.version, e.description, e.author, e.icon,
               e.created_at, e.updated_at, e.download_count, e.rating_average, e.rating_count, e.package_size
        FROM extensions e
        JOIN extension_downloads d ON d.extension_id = e.id
        WHERE d.user_hash = ?
        GROUP BY e.id
        ORDER BY MAX(d.created_at) DESC
    )";

        auto stmt = prepareStatement(sql);
        if (!stmt)
            return result;

        sqlite3_bind_text(stmt.get(), 1, userHash.asPointer(), -1, SQLITE_STATIC);
        while (sqlite3_step(stmt.get()) == SQLITE_ROW)
        {
            DatabaseExtension ext;
            ext.id = getString(stmt.get(), 0);
            ext.name = getString(stmt.get(), 1);
            ext.title = getString(stmt.get(), 2);
            ext.version = getString(stmt.get(), 3);
            ext.description = getString(stmt.get(), 4);
            ext.author = getString(stmt.get(), 5);
            ext.icon = getString(stmt.get(), 6);
            ext.createdAt = getString(stmt.get(), 7);
            ext.updatedAt = getString(stmt.get(), 8);
            ext.downloadCount = getInt(stmt.get(), 9);
            ext.ratingAverage = getDouble(stmt.get(), 10);
            ext.ratingCount = getInt(stmt.get(), 11);
            ext.packageSize = static_cast<size_t>(getInt(stmt.get(), 12));
            result.append(std::move(ext));
        }
        return result;
    }

    Vector<ExtensionActivity> SqliteDatabase::getUserRatingsActivity(String const& userHash)
    {
        Vector<ExtensionActivity> result;
        if (!db || userHash.isEmpty())
            return result;

        std::lock_guard<std::mutex> lock(dbMutex);
        const char* sql = R"(
        SELECT e.id, e.name, e.title, e.version, e.description, e.author, e.icon,
               e.created_at, e.updated_at, e.download_count, e.rating_average, e.rating_count, e.package_size,
               r.created_at, r.rating
        FROM extensions e
        JOIN extension_ratings r ON r.extension_id = e.id
        WHERE r.user_hash = ?
        ORDER BY r.created_at DESC
    )";

        auto stmt = prepareStatement(sql);
        if (!stmt)
            return result;

        sqlite3_bind_text(stmt.get(), 1, userHash.asPointer(), -1, SQLITE_STATIC);
        while (sqlite3_step(stmt.get()) == SQLITE_ROW)
        {
            ExtensionActivity act;
            act.extension.id = getString(stmt.get(), 0);
            act.extension.name = getString(stmt.get(), 1);
            act.extension.title = getString(stmt.get(), 2);
            act.extension.version = getString(stmt.get(), 3);
            act.extension.description = getString(stmt.get(), 4);
            act.extension.author = getString(stmt.get(), 5);
            act.extension.icon = getString(stmt.get(), 6);
            act.extension.createdAt = getString(stmt.get(), 7);
            act.extension.updatedAt = getString(stmt.get(), 8);
            act.extension.downloadCount = getInt(stmt.get(), 9);
            act.extension.ratingAverage = getDouble(stmt.get(), 10);
            act.extension.ratingCount = getInt(stmt.get(), 11);
            act.extension.packageSize = static_cast<size_t>(getInt(stmt.get(), 12));
            act.activityAt = getString(stmt.get(), 13);
            act.rating = getInt(stmt.get(), 14);
            result.append(std::move(act));
        }
        return result;
    }

    Vector<ExtensionActivity> SqliteDatabase::getUserPurchasesActivity(String const& userHash)
    {
        Vector<ExtensionActivity> result;
        if (!db || userHash.isEmpty())
            return result;

        std::lock_guard<std::mutex> lock(dbMutex);
        const char* sql = R"(
        SELECT e.id, e.name, e.title, e.version, e.description, e.author, e.icon,
               e.created_at, e.updated_at, e.download_count, e.rating_average, e.rating_count, e.package_size,
               MIN(d.created_at) AS first_download
        FROM extensions e
        JOIN extension_downloads d ON d.extension_id = e.id
        WHERE d.user_hash = ?
        GROUP BY e.id, e.name, e.title, e.version, e.description, e.author, e.icon,
                 e.created_at, e.updated_at, e.download_count, e.rating_average, e.rating_count, e.package_size
        ORDER BY first_download DESC
    )";

        auto stmt = prepareStatement(sql);
        if (!stmt)
            return result;

        sqlite3_bind_text(stmt.get(), 1, userHash.asPointer(), -1, SQLITE_STATIC);
        while (sqlite3_step(stmt.get()) == SQLITE_ROW)
        {
            ExtensionActivity act;
            act.extension.id = getString(stmt.get(), 0);
            act.extension.name = getString(stmt.get(), 1);
            act.extension.title = getString(stmt.get(), 2);
            act.extension.version = getString(stmt.get(), 3);
            act.extension.description = getString(stmt.get(), 4);
            act.extension.author = getString(stmt.get(), 5);
            act.extension.icon = getString(stmt.get(), 6);
            act.extension.createdAt = getString(stmt.get(), 7);
            act.extension.updatedAt = getString(stmt.get(), 8);
            act.extension.downloadCount = getInt(stmt.get(), 9);
            act.extension.ratingAverage = getDouble(stmt.get(), 10);
            act.extension.ratingCount = getInt(stmt.get(), 11);
            act.extension.packageSize = static_cast<size_t>(getInt(stmt.get(), 12));
            act.activityAt = getString(stmt.get(), 13);
            act.rating = 0;
            result.append(std::move(act));
        }
        return result;
    }
}
