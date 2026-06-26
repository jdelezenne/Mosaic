#pragma once

#include "LlmProvider.hpp"

#include <atomic>
#include <mutex>
#include <thread>

#include <curl/curl.h>

namespace Mosaic
{
    /// @brief Google Gemini API provider implementation
    class GeminiProvider final : public LlmProvider
    {
        MOSAIC_DERIVED_TYPE_INFO(GeminiProvider, LlmProvider)
        MOSAIC_TYPE_DISPLAY_NAME("Google Gemini")

    private:
        LlmConfiguration config;
        std::atomic<bool> requestCancelled{false};
        std::atomic<bool> initialized{false};
        mutable std::mutex mutex;

        // HTTP response handling
        struct ResponseBuffer
        {
            String data;
            String streamBuffer;  // For streaming responses
            bool isStreaming = false;
            StreamingCallback streamingCallback;
            LoggingCallback loggingCallback;
            String aggregatedText;  // Accumulate text across streaming chunks for logging
            bool jsonArrayStarted = false;
            String responseArrayJson;  // Aggregate parsed JSON chunks for inspector
        };

        // Request cancellation support
        struct RequestContext
        {
            std::atomic<bool>* cancelFlag;
            std::thread requestThread;
        };
        std::unique_ptr<RequestContext> currentRequest;

    public:
        GeminiProvider();
        ~GeminiProvider() override;

        // Provider interface
        bool initialize() override;
        void finalize() override;

        bool supportsConversationTracking() const override
        {
            return true;
        }
        bool supportsInstructions() const override
        {
            return true;
        }

        // LlmProvider interface
        bool configure(LlmConfiguration const& config) override;
        LlmConfiguration getConfiguration() const override;
        bool validateConfiguration(LlmConfiguration const& config) const override;
        void requestModels(ModelListCallback callback) override;
        void sendMessage(
            String const& message,
            String const& instructions = "",
            String const& conversationId = "",
            MessageCallback callback = nullptr,
            LoggingCallback loggingCallback = nullptr) override;
        void sendMessageWithHistory(
            Vector<Message> const& history,
            String const& instructions = "",
            String const& conversationId = "",
            MessageCallback callback = nullptr,
            LoggingCallback loggingCallback = nullptr) override;
        void sendMessageStreaming(
            String const& message,
            String const& instructions = "",
            String const& conversationId = "",
            StreamingCallback streamingCallback = nullptr,
            MessageCallback completionCallback = nullptr,
            LoggingCallback loggingCallback = nullptr) override;
        void sendMessageWithHistoryStreaming(
            Vector<Message> const& history,
            String const& instructions = "",
            String const& conversationId = "",
            StreamingCallback streamingCallback = nullptr,
            MessageCallback completionCallback = nullptr,
            LoggingCallback loggingCallback = nullptr) override;
        void cancelRequest() override;
        bool supportsStreaming() const override;

        // Provider-managed defaults
        String getDefaultModel() const override;
        void setDefaultModel(String const& m) override;
        bool getDefaultEnableStreaming() const override;
        void setDefaultEnableStreaming(bool v) override;

    private:
        // HTTP helpers
        void performHttpRequest(
            String const& url,
            String const& body,
            struct curl_slist* headers,
            ResponseBuffer& responseBuffer,
            LlmApiLogEntry& logEntry,
            std::atomic<bool>* cancelFlag);

        static size_t writeCallback(char* ptr, size_t size, size_t count, void* userData);

        // Response parsing
        LlmStreamingChunk parseStreamingChunk(String const& chunk);

        String getModelsUrl() const;
        String getGenerateContentUrl() const;
        String buildApiUrl(String const& endpoint) const;
    };
}
