#pragma once

#include "ChatSessionManager.hpp"
#include "Mosaic/Core/Common.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"

#include <atomic>
#include <chrono>
#include <mutex>
#include <nlohmann/json.hpp>
#include <thread>

namespace Mosaic
{
    /// @brief Service for persisting and loading chat sessions to/from disk
    class ChatStorageService final
    {
    public:
        /// @brief Storage format version for migration support
        static constexpr char const* CurrentVersion = "1.0";

        /// @brief Result of save operations
        struct SaveResult
        {
            bool success = false;
            String error;
        };

        /// @brief Result of load operations
        struct LoadResult
        {
            bool success = false;
            String error;
            int activeSessionIndex = 0;
            Vector<ChatSession> sessions;
        };

    private:
        String storageDirectory;
        String sessionsFilePath;
        String backupFilePath;

        /// @brief Validation limits for safety
        static constexpr size_t MaxFileSize = 50 * 1024 * 1024;  // 50MB
        static constexpr size_t MaxSessionCount = 1000;
        static constexpr size_t MaxMessageCount = 10000;

        /// @brief Throttling configuration
        static constexpr std::chrono::milliseconds SaveThrottleDelay{500};  // 500ms minimum between saves

        /// @brief Background save state
        mutable std::mutex saveMutex;
        mutable std::thread saveThread;
        mutable std::atomic<bool> saveRequested{false};
        mutable std::atomic<bool> shutdownRequested{false};
        mutable std::chrono::steady_clock::time_point lastSaveTime;

        /// @brief Cached session data for background saves
        mutable std::mutex sessionDataMutex;
        mutable nlohmann::json pendingSaveData;

    public:
        explicit ChatStorageService(String const& appDataDirectory);
        ~ChatStorageService();

        // Non-copyable and non-movable
        MOSAIC_NON_COPYABLE_NON_MOVABLE(ChatStorageService)

        /// @brief Initialize storage directory and validate setup
        bool initialize();

        /// @brief Save all sessions to disk with backup (synchronous)
        SaveResult saveSessions(ChatSessionManager const& sessionManager);

        /// @brief Request async save (non-blocking, throttled)
        void saveSessionsAsync(ChatSessionManager const& sessionManager);

        /// @brief Load sessions from disk with fallback to backup
        LoadResult loadSessions();

        /// @brief Get storage file path for debugging
        String const& getStorageFilePath() const
        {
            return sessionsFilePath;
        }

        /// @brief Check if storage file exists
        bool storageExists() const;

        /// @brief Get file size in bytes (returns 0 if file doesn't exist)
        size_t getStorageFileSize() const;

    private:
        /// @brief Convert ChatSession to JSON
        nlohmann::json serializeSession(ChatSession const& session);

        /// @brief Convert JSON to ChatSession
        ChatSession deserializeSession(nlohmann::json const& sessionJson);

        /// @brief Create complete storage JSON structure
        nlohmann::json createStorageJson(ChatSessionManager const& sessionManager);

        /// @brief Validate loaded JSON structure
        bool validateStorageJson(nlohmann::json const& json);

        /// @brief Create backup of existing file
        bool createBackup();

        /// @brief Restore from backup file
        bool restoreFromBackup();

        /// @brief Safely write JSON to file with atomic operation
        bool writeJsonToFile(nlohmann::json const& json, String const& filePath);

        /// @brief Generate timestamp string for metadata
        String getCurrentTimestamp();

        /// @brief Validate session data before serialization
        bool validateSession(ChatSession const& session);

        /// @brief Background save worker thread function
        void saveWorkerThread();

        /// @brief Perform actual disk write (thread-safe)
        SaveResult performSave(nlohmann::json const& data);
    };
}
