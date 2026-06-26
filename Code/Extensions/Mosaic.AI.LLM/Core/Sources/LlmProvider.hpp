#pragma once

#include "Mosaic/Core/Common.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"
#include "Mosaic/Providers/Provider.hpp"

#include <functional>

namespace Mosaic
{
    /// @brief Message structure for chat conversations
    struct Message final
    {
        String role;  // "user" or "assistant"
        String text;
        Vector<String> imageFilePaths;  // optional image attachments for this message
    };

    /// @brief Result of LLM operations
    struct LlmResult final
    {
        bool success = false;
        String error;
    };

    /// @brief Model capabilities as enum flags
    enum class LlmCapability : uint32
    {
        None = 0,
        Text = 1 << 0,             // Text generation/chat
        Vision = 1 << 1,           // Image understanding/input
        FunctionCalling = 1 << 2,  // Function/tool calling
        ImageGeneration = 1 << 3,  // Image generation/creation
        SpeechToText = 1 << 4,     // Speech/audio to text
        TextToSpeech = 1 << 5,     // Text to speech/audio
        Embedding = 1 << 6,        // Text embeddings
        Moderation = 1 << 7,       // Content moderation
    };

    /// @brief Available operations for different capabilities
    enum class LlmOperation : uint32
    {
        None = 0,
        // Image generation operations
        Generate = 1 << 0,   // Generate new image
        Edit = 1 << 1,       // Edit existing image
        Variation = 1 << 2,  // Create variation of image
        // Text operations
        Complete = 1 << 3,  // Text completion
        Chat = 1 << 4,      // Chat conversation
        // Audio operations
        Transcribe = 1 << 5,  // Speech to text
        Synthesize = 1 << 6,  // Text to speech
        // Embedding operations
        Embed = 1 << 7,  // Create embeddings
    };

    /// @brief Check if an LlmCapability has a specific capability flag set
    inline bool hasCapability(LlmCapability capabilities, LlmCapability test)
    {
        return hasFlag(capabilities, test);
    }

    /// @brief Get available operations for a given capability
    inline Vector<LlmOperation> getOperationsForCapability(LlmCapability capability)
    {
        Vector<LlmOperation> operations;

        if (hasCapability(capability, LlmCapability::ImageGeneration))
        {
            operations.append(LlmOperation::Generate);
            operations.append(LlmOperation::Edit);
            operations.append(LlmOperation::Variation);
        }

        if (hasCapability(capability, LlmCapability::Text))
        {
            operations.append(LlmOperation::Chat);
            operations.append(LlmOperation::Complete);
        }

        if (hasCapability(capability, LlmCapability::SpeechToText))
        {
            operations.append(LlmOperation::Transcribe);
        }

        if (hasCapability(capability, LlmCapability::TextToSpeech))
        {
            operations.append(LlmOperation::Synthesize);
        }

        if (hasCapability(capability, LlmCapability::Embedding))
        {
            operations.append(LlmOperation::Embed);
        }

        return operations;
    }

    /// @brief Model information
    struct LlmModel
    {
        String id;
        String name;
        String description;
        LlmCapability capabilities = LlmCapability::None;  // Bit flags indicating model capabilities
    };

    /// @brief LLM provider configuration
    struct LlmConfiguration
    {
        String endpoint;
        String apiKey;
        String model;
        bool enableStreaming = true;
        LlmOperation operation = LlmOperation::Chat;  // Operation to perform
    };

    /// @brief Streaming response data
    struct LlmStreamingChunk
    {
        String content;
        bool isComplete = false;
        String responseId;  // For conversation tracking
    };

    /// @brief Request/response logging for API inspector
    struct LlmApiLogEntry
    {
        double timeSec = 0.0;
        String endpointName;
        String model;
        String requestJson;
        size_t requestBytes = 0;
        String responseJson;
        size_t responseBytes = 0;
        String parsedText;
        String status;
        int statusCode = 0;
    };

    /// @brief Callback function types for async operations
    using ModelListCallback = std::function<void(LlmResult result, Vector<LlmModel> models)>;
    using MessageCallback = std::function<void(LlmResult result, String response, String responseId)>;
    using StreamingCallback = std::function<void(LlmStreamingChunk chunk)>;
    using LoggingCallback = std::function<void(LlmApiLogEntry logEntry)>;

    /// @brief Abstract interface for Large Language Model providers
    /// Extends the base Mosaic Provider interface
    class MOSAIC_API LlmProvider : public Provider
    {
        MOSAIC_DERIVED_TYPE_INFO(LlmProvider, Provider)

    public:
        virtual ~LlmProvider() = default;

        /// @brief Configuration management
        virtual bool configure(LlmConfiguration const& config) = 0;
        virtual LlmConfiguration getConfiguration() const = 0;
        virtual bool validateConfiguration(LlmConfiguration const& config) const = 0;

        /// @brief Model enumeration (async)
        virtual void requestModels(ModelListCallback callback) = 0;

        /// @brief Filter models by required capabilities
        /// @param models The list of models to filter
        /// @param requiredCapabilities The capabilities that models must have (bit flags)
        /// @return Filtered list of models that support all required capabilities
        virtual Vector<LlmModel> filterModelsByCapabilities(
            const Vector<LlmModel>& models,
            LlmCapability requiredCapabilities) const
        {
            Vector<LlmModel> filteredModels;

            for (const auto& model : models)
            {
                if ((model.capabilities & requiredCapabilities) == requiredCapabilities)
                {
                    filteredModels.append(model);
                }
            }

            return filteredModels;
        }

        /// @brief Send a single message (non-streaming)
        virtual void sendMessage(
            String const& message,
            String const& instructions = "",
            String const& conversationId = "",
            MessageCallback callback = nullptr,
            LoggingCallback loggingCallback = nullptr) = 0;

        /// @brief Send a message with conversation history (non-streaming)
        virtual void sendMessageWithHistory(
            Vector<Message> const& history,
            String const& instructions = "",
            String const& conversationId = "",
            MessageCallback callback = nullptr,
            LoggingCallback loggingCallback = nullptr) = 0;

        /// @brief Send a single message (streaming)
        virtual void sendMessageStreaming(
            String const& message,
            String const& instructions = "",
            String const& conversationId = "",
            StreamingCallback streamingCallback = nullptr,
            MessageCallback completionCallback = nullptr,
            LoggingCallback loggingCallback = nullptr) = 0;

        /// @brief Send a message with conversation history (streaming)
        virtual void sendMessageWithHistoryStreaming(
            Vector<Message> const& history,
            String const& instructions = "",
            String const& conversationId = "",
            StreamingCallback streamingCallback = nullptr,
            MessageCallback completionCallback = nullptr,
            LoggingCallback loggingCallback = nullptr) = 0;

        /// @brief Cancel ongoing request
        virtual void cancelRequest() = 0;

        /// @brief Check if provider supports a feature
        virtual bool supportsStreaming() const = 0;
        virtual bool supportsConversationTracking() const = 0;
        virtual bool supportsInstructions() const = 0;

        virtual String getDefaultModel() const = 0;

        virtual void setDefaultModel(String const&) = 0;

        virtual bool getDefaultEnableStreaming() const
        {
            return false;
        }

        virtual void setDefaultEnableStreaming(bool)
        {
        }
    };
}
