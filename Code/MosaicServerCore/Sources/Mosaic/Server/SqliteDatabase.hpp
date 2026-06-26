#pragma once

#include "Mosaic/Core/Common.hpp"
#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/SortedMap.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"

#include <mutex>

// Forward declare SQLite types to avoid including sqlite3.h in header
struct sqlite3;
struct sqlite3_stmt;

namespace Mosaic::Server
{
    struct DatabaseExtension
    {
        String id; // internal DB id
        String name;
        String title;
        String version;
        String description;
        String author;
        String icon;
        String createdAt;
        String updatedAt;
        int downloadCount = 0;
        double ratingAverage = 0.0;
        int ratingCount = 0;
        size_t packageSize = 0;
        Vector<String> categories;
        Vector<String> platforms;
        Vector<String> images;
        Vector<String> tags;
    };

    struct ExtensionFilter
    {
        String category;
        String platform;
        String query; // search term
        String author;
        String sortBy = "name"; // name, rating, downloads, updated
        bool ascending = true;
        int page = 1;
        int pageSize = 20;
        double minRating = 0.0;
    };

    struct ExtensionRating
    {
        String extensionId;
        int rating;
        String userHash;
        String createdAt;
    };

    struct ExtensionActivity
    {
        DatabaseExtension extension;
        String activityAt;
        int rating = 0; // for ratings list; 0 for purchases
    };

    struct UserAccount
    {
        String id;
        String username;
        String name;
        String email;
        String passwordHash;
        bool passwordNeedsReset = false;
        bool verified = false;
        String verifyToken;
        String createdAt;
        bool isAdmin = false;
    };

    class SqliteDatabase
    {
    private:
        sqlite3* db = nullptr;
        String dbPath;
        mutable std::mutex dbMutex;
        bool initialized = false;

    public:
        explicit SqliteDatabase(String const& dbPath);
        ~SqliteDatabase();

        MOSAIC_NON_COPYABLE_NON_MOVABLE(SqliteDatabase)

        // Database lifecycle
        bool initialize();
        bool createTables();
        void close();
        bool isInitialized() const
        {
            return initialized;
        }

        // Extension management
        bool insertExtension(const DatabaseExtension& extension);
        bool updateExtension(const DatabaseExtension& extension);
        bool deleteExtension(String const& id);
        Optional<DatabaseExtension> getExtension(String const& id);
        Vector<DatabaseExtension> getExtensions(const ExtensionFilter& filter = {});
        int getExtensionCount(const ExtensionFilter& filter = {});

        // Categories
        Vector<String> getCategories();
        bool insertCategory(String const& name, String const& displayName = "", String const& iconEmoji = "", String const& description = "");

        // Ratings and reviews
        bool submitRating(const ExtensionRating& rating);
        bool updateRating(const ExtensionRating& rating);
        bool removeRating(String const& extensionId, String const& userHash);
        Vector<ExtensionRating> getRatings(String const& extensionId, int page = 1, int pageSize = 20);
        double calculateAverageRating(String const& extensionId);
        int getRatingCount(String const& extensionId);
        bool updateExtensionRatingCache(String const& extensionId);

        // Download tracking
        bool recordDownload(String const& extensionId, String const& version, String const& platform, String const& userHash = {}, String const& ipAddress = {});
        int getDownloadCount(String const& extensionId);
        SortedMap<String, int> getDownloadStats(String const& extensionId);
        bool updateExtensionDownloadCache(String const& extensionId);

        bool deleteUserData(String const& userHash);

        // User statistics
        int getDistinctDownloadUserCount();
        int getDistinctRatingUserCount();
        int getTotalRatingsCount();

        // Users
        bool createUser(const UserAccount& user);
        bool usernameExists(String const& username);
        bool emailExists(String const& email);
        Optional<UserAccount> getUserByEmail(String const& email);
        Optional<UserAccount> getUserByUsername(String const& username);
        bool verifyUserByToken(String const& token);
        bool updateVerifyTokenByEmail(String const& email, String const& token);
        bool deleteUnverifiedUserByUsernameOlderThan(String const& username, int seconds);
        Optional<UserAccount> getUserByVerifyToken(String const& token);
        Vector<UserAccount> getUsers();
        bool deleteUserByEmail(String const& email);

        bool updateUserPasswordByEmail(String const& email, String const& newPassword);
        bool updateUserUsernameByEmail(String const& email, String const& newUsername);
        bool updateUserNameByEmail(String const& email, String const& newName);
        bool updateUserEmail(String const& email, String const& newEmail);
        bool updateUserVerifiedByEmail(String const& email, bool verified);
        bool updateUserPasswordNeedsResetByEmail(String const& email, bool needsReset);

        bool setUserAdminByEmail(String const& email, bool isAdmin);

        // Assets
        Vector<String> getExtensionAssetNames(String const& extensionId);
        bool insertExtensionAsset(String const& extensionId, String const& assetName);
        bool deleteExtensionAsset(String const& extensionId, String const& assetName);
        bool setExtensionIcon(String const& extensionId, String const& iconName);

        // Admin operations
        bool resetExtensionDownloads(String const& extensionId);
        bool resetExtensionRatings(String const& extensionId);

        // User activity
        Vector<DatabaseExtension> getUserRatedExtensions(String const& userHash);
        Vector<DatabaseExtension> getUserDownloadedExtensions(String const& userHash);
        Vector<ExtensionActivity> getUserRatingsActivity(String const& userHash);
        Vector<ExtensionActivity> getUserPurchasesActivity(String const& userHash);

        // Search and maintenance removed in simplified schema

        // Transactions
        bool beginTransaction();
        bool commitTransaction();
        bool rollbackTransaction();

    private:
        // Query helpers
        std::unique_ptr<sqlite3_stmt, void (*)(sqlite3_stmt*)> prepareStatement(String const& sql);
        bool executeStatement(sqlite3_stmt* stmt);
        String buildWhereClause(const ExtensionFilter& filter);
        String buildOrderByClause(const ExtensionFilter& filter);

        // Binding helpers
        void bindString(sqlite3_stmt* stmt, int index, String const& value);
        void bindInt(sqlite3_stmt* stmt, int index, int value);
        void bindDouble(sqlite3_stmt* stmt, int index, double value);
        void bindBool(sqlite3_stmt* stmt, int index, bool value);

        // Extraction helpers
        String getString(sqlite3_stmt* stmt, int index);
        int getInt(sqlite3_stmt* stmt, int index);
        double getDouble(sqlite3_stmt* stmt, int index);
        bool getBool(sqlite3_stmt* stmt, int index);

        // Extension building
        DatabaseExtension buildExtensionFromRow(sqlite3_stmt* stmt);
        void loadExtensionCategories(DatabaseExtension& extension);
        void loadExtensionPlatforms(DatabaseExtension& extension);
        void loadExtensionAssets(DatabaseExtension& extension);
        void loadExtensionTags(DatabaseExtension& extension);

        // SQL creation
        String getCreateTablesSQL();
        String getCreateIndexesSQL();
        String getCreateTriggersSQL();

        // Error handling
        void logError(String const& operation) const;
        String getLastError() const;
    };
}
