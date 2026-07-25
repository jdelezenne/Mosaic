#include "ChatStorageService.hpp"
#include "Mosaic/Core/Logging.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace Mosaic
{
    ChatStorageService::ChatStorageService(String const& appDataDirectory)
    {
        storageDirectory = (Path(appDataDirectory) / "AI.Chat").string();
        sessionsFilePath = (Path(storageDirectory) / "sessions.json").string();
        backupFilePath = (Path(storageDirectory) / "sessions.json.backup").string();
        lastSaveTime = std::chrono::steady_clock::now();
    }

    ChatStorageService::~ChatStorageService()
    {
        // Signal shutdown and wait for background thread to complete
        shutdownRequested.store(true);

        if (saveThread.joinable())
        {
            saveThread.join();
        }
    }

    bool ChatStorageService::initialize()
    {
        MOSAIC_LOG_DEBUG("AI.Chat", "Initializing chat storage service");

        try
        {
            if (!FileUtilities::createDirectories(storageDirectory))
            {
                MOSAIC_LOG_ERROR("AI.Chat", "Failed to create storage directory");
                return false;
            }

            MOSAIC_LOG_INFO("AI.Chat", "Chat storage initialized at: {}", storageDirectory);
            return true;
        }
        catch (std::exception const& e)
        {
            MOSAIC_LOG_ERROR("AI.Chat", "Exception during storage initialization: {}", e.what());
            return false;
        }
    }

    ChatStorageService::SaveResult ChatStorageService::saveSessions(ChatSessionManager const& sessionManager)
    {
        MOSAIC_LOG_DEBUG("AI.Chat", "Saving chat sessions to disk");

        SaveResult result;

        try
        {
            // Validate session count
            if (sessionManager.getSessionCount() > static_cast<int>(MaxSessionCount))
            {
                result.error = "Too many sessions to save";
                MOSAIC_LOG_ERROR("AI.Chat", "Too many sessions to save");
                return result;
            }

            // Create backup before saving
            if (storageExists() && !createBackup())
            {
                result.error = "Failed to create backup";
                MOSAIC_LOG_WARNING("AI.Chat", "Failed to create backup");
                // Continue anyway - backup failure shouldn't prevent saving
            }

            // Generate storage JSON
            nlohmann::json storageJson = createStorageJson(sessionManager);

            // Atomic write to temporary file first
            String const tempPath = sessionsFilePath + ".tmp";
            if (!writeJsonToFile(storageJson, tempPath))
            {
                result.error = "Failed to write temporary file";
                MOSAIC_LOG_ERROR("AI.Chat", "Failed to write temporary file");
                return result;
            }

            // Atomic rename to final location
            if (!FileUtilities::rename(tempPath, sessionsFilePath))
            {
                result.error = "Failed to finalize save: rename failed";
                MOSAIC_LOG_ERROR("AI.Chat", "Failed to finalize save: rename failed");

                // Clean up temp file
                FileUtilities::remove(tempPath);
                return result;
            }

            result.success = true;
            MOSAIC_LOG_INFO("AI.Chat", "Successfully saved {} chat sessions", sessionManager.getSessionCount());
            return result;
        }
        catch (std::exception const& e)
        {
            result.error = String("Exception during save: ") + e.what();
            MOSAIC_LOG_ERROR("AI.Chat", "Exception during save: {}", e.what());
            return result;
        }
    }

    void ChatStorageService::saveSessionsAsync(ChatSessionManager const& sessionManager)
    {
        try
        {
            // Validate session count early
            if (sessionManager.getSessionCount() > static_cast<int>(MaxSessionCount))
            {
                MOSAIC_LOG_ERROR("AI.Chat", "Too many sessions for async save");
                return;
            }

            // Create JSON data on calling thread (fast)
            nlohmann::json storageJson = createStorageJson(sessionManager);

            // Update pending save data thread-safely
            {
                std::lock_guard<std::mutex> lock(sessionDataMutex);
                pendingSaveData = std::move(storageJson);
            }

            // Start background save worker if not already running
            {
                std::lock_guard<std::mutex> lock(saveMutex);
                if (!saveThread.joinable() && !shutdownRequested.load())
                {
                    saveThread = std::thread(&ChatStorageService::saveWorkerThread, this);
                }
            }

            // Signal save request
            saveRequested.store(true);

            MOSAIC_LOG_DEBUG("AI.Chat", "Async save requested for {} sessions", sessionManager.getSessionCount());
        }
        catch (std::exception const& e)
        {
            MOSAIC_LOG_ERROR("AI.Chat", "Exception during async save request: {}", e.what());
        }
    }

    void ChatStorageService::saveWorkerThread()
    {
        MOSAIC_LOG_DEBUG("AI.Chat", "Background save worker started");

        while (!shutdownRequested.load())
        {
            if (saveRequested.load())
            {
                // Check throttling
                auto now = std::chrono::steady_clock::now();
                auto timeSinceLastSave = std::chrono::duration_cast<std::chrono::milliseconds>(now - lastSaveTime);

                if (timeSinceLastSave >= SaveThrottleDelay)
                {
                    // Get data to save
                    nlohmann::json dataToSave;
                    {
                        std::lock_guard<std::mutex> lock(sessionDataMutex);
                        dataToSave = pendingSaveData;
                    }

                    if (!dataToSave.empty())
                    {
                        // Perform the actual save
                        SaveResult result = performSave(dataToSave);

                        if (result.success)
                        {
                            MOSAIC_LOG_DEBUG("AI.Chat", "Background save completed successfully");
                        }
                        else
                        {
                            MOSAIC_LOG_WARNING("AI.Chat", "Background save failed: {}", result.error);
                        }

                        lastSaveTime = std::chrono::steady_clock::now();
                    }

                    // Clear save request
                    saveRequested.store(false);
                }
                else
                {
                    // Wait for throttle delay
                    std::this_thread::sleep_for(SaveThrottleDelay - timeSinceLastSave);
                }
            }
            else
            {
                // No save requested, sleep briefly
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
        }

        // Final save on shutdown if requested
        if (saveRequested.load())
        {
            nlohmann::json dataToSave;
            {
                std::lock_guard<std::mutex> lock(sessionDataMutex);
                dataToSave = pendingSaveData;
            }

            if (!dataToSave.empty())
            {
                SaveResult result = performSave(dataToSave);
                if (result.success)
                {
                    MOSAIC_LOG_DEBUG("AI.Chat", "Final shutdown save completed");
                }
                else
                {
                    MOSAIC_LOG_WARNING("AI.Chat", "Final shutdown save failed: {}", result.error);
                }
            }
        }

        MOSAIC_LOG_DEBUG("AI.Chat", "Background save worker stopped");
    }

    ChatStorageService::SaveResult ChatStorageService::performSave(nlohmann::json const& data)
    {
        SaveResult result;

        try
        {
            // Create backup before saving
            if (storageExists() && !createBackup())
            {
                MOSAIC_LOG_WARNING("AI.Chat", "Failed to create backup during async save");
                // Continue anyway - backup failure shouldn't prevent saving
            }

            // Atomic write to temporary file first
            String const tempPath = sessionsFilePath + ".tmp";
            if (!writeJsonToFile(data, tempPath))
            {
                result.error = "Failed to write temporary file";
                MOSAIC_LOG_ERROR("AI.Chat", "Failed to write temporary file during async save");
                return result;
            }

            // Atomic rename to final location
            if (!FileUtilities::rename(tempPath, sessionsFilePath))
            {
                result.error = "Failed to finalize save: rename failed";
                MOSAIC_LOG_ERROR("AI.Chat", "Failed to finalize save: rename failed");

                // Clean up temp file
                FileUtilities::remove(tempPath);
                return result;
            }

            result.success = true;
            return result;
        }
        catch (std::exception const& e)
        {
            result.error = String("Exception during async save: ") + e.what();
            MOSAIC_LOG_ERROR("AI.Chat", "Exception during async save: {}", e.what());
            return result;
        }
    }

    ChatStorageService::LoadResult ChatStorageService::loadSessions()
    {
        MOSAIC_LOG_DEBUG("AI.Chat", "Loading chat sessions from disk");

        LoadResult result;

        if (!storageExists())
        {
            MOSAIC_LOG_INFO("AI.Chat", "No existing sessions file found, starting fresh");
            result.success = true;
            return result;
        }

        try
        {
            // Check file size for safety
            size_t const fileSize = getStorageFileSize();
            if (fileSize > MaxFileSize)
            {
                result.error = "Storage file too large";
                MOSAIC_LOG_ERROR("AI.Chat", "Storage file too large");
                return result;
            }

            // Load and parse JSON
            std::ifstream file{std::string(sessionsFilePath)};
            if (!file.is_open())
            {
                result.error = "Cannot open storage file";
                MOSAIC_LOG_ERROR("AI.Chat", "Cannot open storage file");

                // Try backup
                if (restoreFromBackup())
                {
                    return loadSessions(); // Recursive call after backup restore
                }
                return result;
            }

            nlohmann::json storageJson;
            try
            {
                file >> storageJson;
            }
            catch (nlohmann::json::exception const& e)
            {
                result.error = "Invalid JSON format: " + String(e.what());
                MOSAIC_LOG_ERROR("AI.Chat", "Invalid JSON format: {}", e.what());

                // Try backup
                if (restoreFromBackup())
                {
                    return loadSessions(); // Recursive call after backup restore
                }
                return result;
            }

            // Validate structure
            if (!validateStorageJson(storageJson))
            {
                result.error = "Invalid storage format";
                MOSAIC_LOG_ERROR("AI.Chat", "Invalid storage format");
                return result;
            }

            // Extract data
            if (storageJson.contains("activeSessionIndex") && storageJson["activeSessionIndex"].is_number())
            {
                result.activeSessionIndex = storageJson["activeSessionIndex"].get<int>();
            }

            if (storageJson.contains("sessions") && storageJson["sessions"].is_array())
            {
                auto const& sessionsArray = storageJson["sessions"];
                result.sessions.reserve(sessionsArray.size());

                for (auto const& sessionJson : sessionsArray)
                {
                    try
                    {
                        ChatSession session = deserializeSession(sessionJson);
                        if (validateSession(session))
                        {
                            result.sessions.append(std::move(session));
                        }
                        else
                        {
                            MOSAIC_LOG_WARNING("AI.Chat", "Skipped invalid session during load");
                        }
                    }
                    catch (std::exception const& e)
                    {
                        MOSAIC_LOG_WARNING("AI.Chat", "Failed to deserialize session: {}", e.what());
                    }
                }
            }

            // Validate active session index
            if (result.activeSessionIndex >= static_cast<int>(result.sessions.getCount()))
            {
                result.activeSessionIndex = result.sessions.isEmpty() ? 0 : static_cast<int>(result.sessions.getCount()) - 1;
            }

            result.success = true;
            MOSAIC_LOG_INFO("AI.Chat", "Successfully loaded {} chat sessions", result.sessions.getCount());
            return result;
        }
        catch (std::exception const& e)
        {
            result.error = String("Exception during load: ") + e.what();
            MOSAIC_LOG_ERROR("AI.Chat", "Exception during load: {}", e.what());
            return result;
        }
    }

    bool ChatStorageService::storageExists() const
    {
        return FileUtilities::exists(sessionsFilePath);
    }

    size_t ChatStorageService::getStorageFileSize() const
    {
        try
        {
            if (!storageExists())
            {
                return 0;
            }

            return FileUtilities::fileSize(sessionsFilePath);
        }
        catch (...)
        {
            return 0;
        }
    }

    nlohmann::json ChatStorageService::serializeSession(ChatSession const& session)
    {
        nlohmann::json sessionJson;

        sessionJson["title"] = session.title;
        sessionJson["assistantInstructions"] = session.assistantInstructions;
        sessionJson["providerType"] = session.providerType;
        sessionJson["model"] = session.model;
        sessionJson["lastResponseId"] = session.lastResponseId;
        sessionJson["useResponsesAPI"] = session.useResponsesAPI;
        sessionJson["opened"] = session.opened;
        sessionJson["createdEpochSec"] = session.createdEpochSec;
        sessionJson["lastUsedEpochSec"] = session.lastUsedEpochSec;
        sessionJson["created"] = getCurrentTimestamp();
        sessionJson["lastModified"] = getCurrentTimestamp();

        // Serialize messages
        nlohmann::json messagesArray = nlohmann::json::array();
        for (auto const& message : session.history)
        {
            nlohmann::json messageJson;
            messageJson["role"] = message.role;
            messageJson["text"] = message.text;
            if (!message.imageFilePaths.isEmpty())
            {
                nlohmann::json images = nlohmann::json::array();
                for (auto const& p : message.imageFilePaths)
                {
                    images.push_back(p);
                }
                messageJson["images"] = images;
            }
            messageJson["timestamp"] = getCurrentTimestamp();
            messagesArray.push_back(messageJson);
        }
        sessionJson["messages"] = messagesArray;

        return sessionJson;
    }

    ChatSession ChatStorageService::deserializeSession(nlohmann::json const& sessionJson)
    {
        ChatSession session;

        if (sessionJson.contains("title") && sessionJson["title"].is_string())
        {
            session.title = sessionJson["title"].get<String>();
        }

        if (sessionJson.contains("assistantInstructions") && sessionJson["assistantInstructions"].is_string())
        {
            session.assistantInstructions = sessionJson["assistantInstructions"].get<String>();
        }

        if (sessionJson.contains("providerType") && sessionJson["providerType"].is_string())
        {
            session.providerType = sessionJson["providerType"].get<String>();
        }

        if (sessionJson.contains("model") && sessionJson["model"].is_string())
        {
            session.model = sessionJson["model"].get<String>();
        }

        if (sessionJson.contains("lastResponseId") && sessionJson["lastResponseId"].is_string())
        {
            session.lastResponseId = sessionJson["lastResponseId"].get<String>();
        }

        if (sessionJson.contains("useResponsesAPI") && sessionJson["useResponsesAPI"].is_boolean())
        {
            session.useResponsesAPI = sessionJson["useResponsesAPI"].get<bool>();
        }

        if (sessionJson.contains("opened") && sessionJson["opened"].is_boolean())
        {
            session.opened = sessionJson["opened"].get<bool>();
        }

        if (sessionJson.contains("createdEpochSec") && (sessionJson["createdEpochSec"].is_number_float() || sessionJson["createdEpochSec"].is_number_integer()))
        {
            session.createdEpochSec = sessionJson["createdEpochSec"].get<double>();
        }

        if (sessionJson.contains("lastUsedEpochSec") && (sessionJson["lastUsedEpochSec"].is_number_float() || sessionJson["lastUsedEpochSec"].is_number_integer()))
        {
            session.lastUsedEpochSec = sessionJson["lastUsedEpochSec"].get<double>();
        }

        // Deserialize messages
        if (sessionJson.contains("messages") && sessionJson["messages"].is_array())
        {
            auto const& messagesArray = sessionJson["messages"];
            session.history.reserve(messagesArray.size());

            for (auto const& messageJson : messagesArray)
            {
                if (messageJson.contains("role") && messageJson.contains("text") &&
                    messageJson["role"].is_string() && messageJson["text"].is_string())
                {
                    Message message;
                    message.role = messageJson["role"].get<String>();
                    message.text = messageJson["text"].get<String>();

                    if (messageJson.contains("images") && messageJson["images"].is_array())
                    {
                        for (auto const& v : messageJson["images"])
                        {
                            if (v.is_string())
                                message.imageFilePaths.append(v.get<String>());
                        }
                    }
                    session.history.append(message);
                }
            }
        }

        return session;
    }

    nlohmann::json ChatStorageService::createStorageJson(ChatSessionManager const& sessionManager)
    {
        nlohmann::json storageJson;

        storageJson["version"] = CurrentVersion;
        storageJson["created"] = getCurrentTimestamp();
        storageJson["lastModified"] = getCurrentTimestamp();
        storageJson["activeSessionIndex"] = sessionManager.getActiveSessionIndex();

        nlohmann::json sessionsArray = nlohmann::json::array();
        for (int i = 0; i < sessionManager.getSessionCount(); ++i)
        {
            try
            {
                ChatSession const& session = sessionManager.getSession(i);
                if (validateSession(session))
                {
                    sessionsArray.push_back(serializeSession(session));
                }
                else
                {
                    MOSAIC_LOG_WARNING("AI.Chat", "Skipped invalid session during save");
                }
            }
            catch (std::exception const& e)
            {
                MOSAIC_LOG_WARNING("AI.Chat", "Failed to serialize session {}: {}", i, e.what());
            }
        }

        storageJson["sessions"] = sessionsArray;
        return storageJson;
    }

    bool ChatStorageService::validateStorageJson(nlohmann::json const& json)
    {
        if (!json.is_object())
        {
            return false;
        }

        // Check version
        if (!json.contains("version") || !json["version"].is_string())
        {
            return false;
        }

        // For now, only support current version
        String const version = json["version"].get<String>();
        if (version != CurrentVersion)
        {
            MOSAIC_LOG_WARNING("AI.Chat", "Unsupported storage version: {}", version);
            // Could add migration logic here in the future
            return false;
        }

        // Check sessions array
        if (json.contains("sessions"))
        {
            if (!json["sessions"].is_array())
            {
                return false;
            }

            // Validate session count limit
            if (json["sessions"].size() > MaxSessionCount)
            {
                MOSAIC_LOG_ERROR("AI.Chat", "Too many sessions in storage file: {}", json["sessions"].size());
                return false;
            }
        }

        return true;
    }

    bool ChatStorageService::createBackup()
    {
        if (!FileUtilities::copyFile(sessionsFilePath, backupFilePath, true))
        {
            MOSAIC_LOG_ERROR("AI.Chat", "Failed to copy file for backup");
            return false;
        }

        MOSAIC_LOG_DEBUG("AI.Chat", "Created backup file");
        return true;
    }

    bool ChatStorageService::restoreFromBackup()
    {
        if (!FileUtilities::exists(backupFilePath))
        {
            MOSAIC_LOG_WARNING("AI.Chat", "No backup file available for restore");
            return false;
        }

        if (!FileUtilities::copyFile(backupFilePath, sessionsFilePath, true))
        {
            MOSAIC_LOG_ERROR("AI.Chat", "Failed to restore from backup");
            return false;
        }

        MOSAIC_LOG_INFO("AI.Chat", "Restored sessions from backup file");
        return true;
    }

    bool ChatStorageService::writeJsonToFile(nlohmann::json const& json, String const& filePath)
    {
        try
        {
            std::ofstream file{std::string(filePath)};
            if (!file.is_open())
            {
                MOSAIC_LOG_ERROR("AI.Chat", "Cannot open file for writing: {}", filePath);
                return false;
            }

            file << json.dump(2); // Pretty print with 2-space indent
            file.close();

            if (!file.good())
            {
                MOSAIC_LOG_ERROR("AI.Chat", "Error writing to file: {}", filePath);
                return false;
            }

            return true;
        }
        catch (std::exception const& e)
        {
            MOSAIC_LOG_ERROR("AI.Chat", "Exception writing JSON to file: {}", e.what());
            return false;
        }
    }

    String ChatStorageService::getCurrentTimestamp()
    {
        auto now = std::chrono::system_clock::now();
        auto time_t = std::chrono::system_clock::to_time_t(now);

        std::stringstream ss;
        ss << std::put_time(std::gmtime(&time_t), "%Y-%m-%dT%H:%M:%SZ");
        return ss.str();
    }

    bool ChatStorageService::validateSession(ChatSession const& session)
    {
        // Validate title
        if (session.title.isEmpty() || session.title.getCount() > 1000)
        {
            return false;
        }

        // Validate message count
        if (session.history.getCount() > MaxMessageCount)
        {
            return false;
        }

        // Validate messages
        for (auto const& message : session.history)
        {
            if (message.role.isEmpty() || message.text.isEmpty())
            {
                return false;
            }

            if (message.role != "user" && message.role != "assistant")
            {
                return false;
            }

            if (message.text.getCount() > 1000000) // 1MB per message
            {
                return false;
            }
        }

        // Validate instructions length
        if (session.assistantInstructions.getCount() > 100000) // 100KB
        {
            return false;
        }

        return true;
    }
}
