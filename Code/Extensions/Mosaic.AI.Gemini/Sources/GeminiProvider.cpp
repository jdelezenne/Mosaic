#include "GeminiProvider.hpp"

#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Core/TypeInfo/TypeInfo.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"

#include <algorithm>
#include <chrono>

#include <nlohmann/json.hpp>

namespace Mosaic
{
    namespace
    {
        nlohmann::json buildGenerateContentPayload(
            Vector<Message> const& history,
            String const& instructions,
            bool enableStreaming)
        {
            nlohmann::json payload;

            // Build contents array
            nlohmann::json contents = nlohmann::json::array();

            // Add system instructions as the first message if provided
            if (!instructions.isEmpty())
            {
                contents.push_back({{"role", "model"},
                                    {"parts", {{{"text", instructions}}}}});
            }

            // Add conversation history
            for (auto const& msg : history)
            {
                String role = (msg.role == "assistant") ? "model" : "user";
                contents.push_back({{"role", role},
                                    {"parts", {{{"text", msg.text}}}}});
            }

            payload["contents"] = contents;

            // Add generation config
            nlohmann::json generationConfig;
            if (enableStreaming)
            {
                // Gemini uses different streaming parameter
                generationConfig["stream"] = true;
            }
            payload["generationConfig"] = generationConfig;

            return payload;
        }

        LlmCapability determineModelCapabilities(String const& modelId)
        {
            LlmCapability capabilities = LlmCapability::None;
            String lowerModelId = modelId;
            std::transform(lowerModelId.begin(), lowerModelId.end(), lowerModelId.begin(), ::tolower);

            // Gemini models generally have text capabilities
            if (lowerModelId.findFirst("gemini") != String::InvalidIndex)
            {
                capabilities |= LlmCapability::Text;

                // Most Gemini models have vision capabilities
                if (lowerModelId.findFirst("gemini-1.5") != String::InvalidIndex ||
                    lowerModelId.findFirst("gemini-pro-vision") != String::InvalidIndex ||
                    lowerModelId.findFirst("gemini-1.0-pro-vision") != String::InvalidIndex)
                {
                    capabilities |= LlmCapability::Vision;
                }

                // Function calling for Pro models
                if (lowerModelId.findFirst("pro") != String::InvalidIndex)
                {
                    capabilities |= LlmCapability::FunctionCalling;
                }
            }
            // Embedding models
            else if (lowerModelId.findFirst("embedding") != String::InvalidIndex)
            {
                capabilities |= LlmCapability::Embedding;
            }

            return capabilities;
        }

        String parseNonStreamingResponse(nlohmann::json const& json, String& responseId)
        {
            if (json.contains("candidates") && json["candidates"].is_array() && !json["candidates"].empty())
            {
                auto const& candidate = json["candidates"][0];
                if (candidate.contains("content") && candidate["content"].contains("parts"))
                {
                    auto const& parts = candidate["content"]["parts"];

                    if (parts.is_array() && !parts.empty())
                    {
                        String aggregated;
                        for (auto const& part : parts)
                        {
                            if (part.contains("text") && part["text"].is_string())
                            {
                                aggregated += part["text"].get<String>();
                            }
                        }

                        return aggregated;
                    }
                }
            }

            return "";
        }
    }

    MOSAIC_REGISTER_TYPE_INFO(GeminiProvider)

    GeminiProvider::GeminiProvider()
    {
        config.endpoint = "https://generativelanguage.googleapis.com/v1beta/models/";
        config.model = "";
        config.enableStreaming = true;
    }

    GeminiProvider::~GeminiProvider()
    {
        finalize();
    }

    bool GeminiProvider::initialize()
    {
        if (initialized.load())
        {
            return true;
        }

        MOSAIC_LOG_INFO("AI.Gemini", "Initializing Gemini provider");
        initialized.store(true);
        return true;
    }

    void GeminiProvider::finalize()
    {
        if (!initialized.load())
        {
            return;
        }

        MOSAIC_LOG_INFO("AI.Gemini", "Finalizing Gemini provider");
        cancelRequest();
        initialized.store(false);
    }

    bool GeminiProvider::configure(LlmConfiguration const& newConfig)
    {
        if (!validateConfiguration(newConfig))
        {
            return false;
        }

        std::lock_guard<std::mutex> lock(mutex);
        config = newConfig;
        MOSAIC_LOG_INFO("AI.Gemini", "Configuration updated");
        return true;
    }

    LlmConfiguration GeminiProvider::getConfiguration() const
    {
        std::lock_guard<std::mutex> lock(mutex);
        LlmConfiguration snapshot = config;
        snapshot.apiKey = ExtensionSettings::get<String>("apiKey");
        String savedModel = ExtensionSettings::get<String>("model");
        if (!savedModel.isEmpty())
        {
            snapshot.model = savedModel;
        }
        bool savedStreaming = ExtensionSettings::get<bool>("enableStreaming");
        snapshot.enableStreaming = savedStreaming;
        return snapshot;
    }

    bool GeminiProvider::validateConfiguration(LlmConfiguration const& config) const
    {
        return !config.apiKey.isEmpty() && !config.model.isEmpty();
    }

    void GeminiProvider::requestModels(ModelListCallback callback)
    {
        if (!callback)
            return;

        LlmConfiguration current = getConfiguration();
        String apiKey = current.apiKey;

        if (apiKey.isEmpty())
        {
            callback({false, "API key not configured"}, {});
            return;
        }

        // Run in background thread
        std::thread([this, callback, apiKey]()
                    {
                        Vector<LlmModel> models;
                        LlmResult result;

                        try
                        {
                            CURL* curl = curl_easy_init();

                            if (!curl)
                            {
                                result.error = "Failed to initialize HTTP client";
                                callback(result, models);
                                return;
                            }

                            String modelsUrl = getModelsUrl();
                            ResponseBuffer response;

                            curl_easy_setopt(curl, CURLOPT_URL, modelsUrl.asPointer());
                            curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeCallback);
                            curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
                            curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);

                            CURLcode res = curl_easy_perform(curl);
                            curl_easy_cleanup(curl);

                            if (res == CURLE_OK)
                            {
                                auto json = nlohmann::json::parse(response.data);
                                if (json.contains("models") && json["models"].is_array())
                                {
                                    for (auto const& model : json["models"])
                                    {
                                        if (model.contains("name") && model["name"].is_string())
                                        {
                                            String fullName = model["name"].get<String>();

                                            // Extract model ID from full name (e.g., "models/gemini-pro" -> "gemini-pro")
                                            size_t pos = fullName.findLastOf('/');
                                            String modelId = (pos != String::InvalidIndex) ? String(fullName.substring(pos + 1)) : String(fullName);

                                            LlmModel llmModel;
                                            llmModel.id = modelId;
                                            llmModel.name = modelId;

                                            if (model.contains("displayName") && model["displayName"].is_string())
                                            {
                                                llmModel.name = model["displayName"].get<String>();
                                            }

                                            if (model.contains("description") && model["description"].is_string())
                                            {
                                                llmModel.description = model["description"].get<String>();
                                            }

                                            // Determine model capabilities based on model ID
                                            llmModel.capabilities = determineModelCapabilities(modelId);

                                            models.append(llmModel);
                                        }
                                    }
                                    result.success = true;
                                }
                                else
                                {
                                    result.error = "Invalid models response format";
                                }
                            }
                            else
                            {
                                result.error = String("HTTP request failed: ") + curl_easy_strerror(res);
                            }
                        }
                        catch (std::exception const& e)
                        {
                            result.error = String("Exception: ") + e.what();
                        }

                        callback(result, models);
                    })
            .detach();
    }

    void GeminiProvider::sendMessage(
        String const& message,
        String const& instructions,
        String const& conversationId,
        MessageCallback callback,
        LoggingCallback loggingCallback)
    {
        Vector<Message> history;
        history.append({
            .role = "user",
            .text = message,
        });

        sendMessageWithHistory(history, instructions, conversationId, callback, loggingCallback);
    }

    void GeminiProvider::sendMessageWithHistory(
        Vector<Message> const& history,
        String const& instructions,
        String const& conversationId,
        MessageCallback callback,
        LoggingCallback loggingCallback)
    {
        sendMessageWithHistoryStreaming(history, instructions, conversationId, nullptr, callback, loggingCallback);
    }

    void GeminiProvider::sendMessageStreaming(
        String const& message,
        String const& instructions,
        String const& conversationId,
        StreamingCallback streamingCallback,
        MessageCallback completionCallback,
        LoggingCallback loggingCallback)
    {
        Vector<Message> history;
        history.append({
            .role = "user",
            .text = message,
        });

        sendMessageWithHistoryStreaming(history, instructions, conversationId, streamingCallback, completionCallback, loggingCallback);
    }

    void GeminiProvider::sendMessageWithHistoryStreaming(
        Vector<Message> const& history,
        String const& instructions,
        String const& conversationId,
        StreamingCallback streamingCallback,
        MessageCallback completionCallback,
        LoggingCallback loggingCallback)
    {
        LlmConfiguration current = getConfiguration();
        String apiKey = current.apiKey;
        String model = current.model;
        bool enableStreaming = current.enableStreaming && streamingCallback != nullptr;

        if (apiKey.isEmpty() || model.isEmpty())
        {
            if (completionCallback)
            {
                completionCallback({false, "Configuration incomplete"}, "", "");
            }

            return;
        }

        // Cancel any existing request
        cancelRequest();

        // Create new request context
        currentRequest = std::make_unique<RequestContext>();
        currentRequest->cancelFlag = &requestCancelled;
        requestCancelled.store(false);

        // Launch request in background thread
        currentRequest->requestThread = std::thread([=, this]()
                                                    {
                                                        LlmResult result;
                                                        String response, responseId;

                                                        try
                                                        {
                                                            CURL* curl = curl_easy_init();
                                                            if (!curl)
                                                            {
                                                                result.error = "Failed to initialize HTTP client";
                                                                if (completionCallback)
                                                                    completionCallback(result, response, responseId);
                                                                return;
                                                            }

                                                            // Build payload
                                                            auto payload = buildGenerateContentPayload(history, instructions, enableStreaming);
                                                            String body = payload.dump();

                                                            // Build URL
                                                            String url = getGenerateContentUrl();

                                                            // Setup request
                                                            ResponseBuffer responseBuffer;
                                                            responseBuffer.isStreaming = enableStreaming;
                                                            responseBuffer.streamingCallback = streamingCallback;
                                                            responseBuffer.loggingCallback = loggingCallback;

                                                            struct curl_slist* headers = nullptr;
                                                            headers = curl_slist_append(headers, "Content-Type: application/json");
                                                            if (enableStreaming)
                                                            {
                                                                headers = curl_slist_append(headers, "Accept: text/event-stream");
                                                            }

                                                            curl_easy_setopt(curl, CURLOPT_URL, url.asPointer());
                                                            curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
                                                            curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.asPointer());
                                                            curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeCallback);
                                                            curl_easy_setopt(curl, CURLOPT_WRITEDATA, &responseBuffer);
                                                            curl_easy_setopt(curl, CURLOPT_TIMEOUT, 30L);

                                                            // Log request
                                                            if (loggingCallback)
                                                            {
                                                                LlmApiLogEntry logEntry;
                                                                auto now = std::chrono::steady_clock::now();
                                                                auto duration = now.time_since_epoch();
                                                                logEntry.timeSec = std::chrono::duration_cast<std::chrono::duration<double>>(duration).count();
                                                                logEntry.endpointName = "generateContent";
                                                                logEntry.model = model;
                                                                logEntry.requestJson = payload.dump(2);
                                                                logEntry.requestBytes = body.getCount();
                                                                logEntry.status = "Sending...";
                                                                loggingCallback(logEntry);
                                                            }

                                                            CURLcode res = curl_easy_perform(curl);

                                                            curl_slist_free_all(headers);
                                                            curl_easy_cleanup(curl);

                                                            if (res == CURLE_OK && !requestCancelled.load())
                                                            {
                                                                if (!enableStreaming)
                                                                {
                                                                    // Parse non-streaming response
                                                                    auto json = nlohmann::json::parse(responseBuffer.data);
                                                                    if (json.contains("error"))
                                                                    {
                                                                        auto const& err = json["error"];
                                                                        if (err.contains("message") && err["message"].is_string())
                                                                        {
                                                                            result.error = err["message"].get<String>();
                                                                        }
                                                                        else
                                                                        {
                                                                            result.error = "API error";
                                                                        }
                                                                    }
                                                                    else if (json.contains("promptFeedback") && json["promptFeedback"].contains("blockReason"))
                                                                    {
                                                                        String reason = json["promptFeedback"]["blockReason"].dump();
                                                                        result.error = String("Blocked by safety settings: ") + reason;
                                                                    }
                                                                    else
                                                                    {
                                                                        response = parseNonStreamingResponse(json, responseId);
                                                                        result.success = !response.isEmpty();
                                                                        if (!result.success)
                                                                        {
                                                                            result.error = "Empty response from API";
                                                                        }
                                                                    }

                                                                    if (loggingCallback)
                                                                    {
                                                                        LlmApiLogEntry logEntry;
                                                                        auto now = std::chrono::steady_clock::now();
                                                                        auto duration = now.time_since_epoch();
                                                                        logEntry.timeSec = std::chrono::duration_cast<std::chrono::duration<double>>(duration).count();
                                                                        logEntry.endpointName = enableStreaming ? "streamGenerateContent" : "generateContent";
                                                                        logEntry.model = model;
                                                                        logEntry.responseJson = json.dump(2);
                                                                        logEntry.responseBytes = responseBuffer.data.getCount();
                                                                        logEntry.parsedText = response;
                                                                        logEntry.status = result.success ? "OK" : result.error;
                                                                        loggingCallback(logEntry);
                                                                    }
                                                                }
                                                                else
                                                                {
                                                                    // Streaming was handled in writeCallback; emit final log entry with aggregated text
                                                                    result.success = true;
                                                                    if (loggingCallback)
                                                                    {
                                                                        LlmApiLogEntry logEntry;
                                                                        auto now = std::chrono::steady_clock::now();
                                                                        auto duration = now.time_since_epoch();
                                                                        logEntry.timeSec = std::chrono::duration_cast<std::chrono::duration<double>>(duration).count();
                                                                        logEntry.endpointName = "streamGenerateContent";
                                                                        logEntry.model = model;
                                                                        logEntry.responseJson = responseBuffer.data;
                                                                        logEntry.responseBytes = responseBuffer.data.getCount();
                                                                        logEntry.parsedText = responseBuffer.aggregatedText;
                                                                        logEntry.status = "OK";
                                                                        loggingCallback(logEntry);
                                                                    }
                                                                }
                                                            }
                                                            else if (requestCancelled.load())
                                                            {
                                                                result.error = "Request cancelled";
                                                            }
                                                            else
                                                            {
                                                                result.error = String("HTTP request failed: ") + curl_easy_strerror(res);
                                                            }
                                                        }
                                                        catch (std::exception const& e)
                                                        {
                                                            result.error = String("Exception: ") + e.what();
                                                        }

                                                        if (completionCallback && !requestCancelled.load())
                                                        {
                                                            completionCallback(result, response, responseId);
                                                        }
                                                    });
    }

    void GeminiProvider::cancelRequest()
    {
        requestCancelled.store(true);

        if (currentRequest && currentRequest->requestThread.joinable())
        {
            currentRequest->requestThread.join();
        }
        currentRequest.reset();
    }

    bool GeminiProvider::supportsStreaming() const
    {
        return true;
    }

    String GeminiProvider::getDefaultModel() const
    {
        std::lock_guard<std::mutex> lock(mutex);
        return config.model;
    }

    void GeminiProvider::setDefaultModel(String const& m)
    {
        std::lock_guard<std::mutex> lock(mutex);
        config.model = m;
        ExtensionSettings::set("model", m);
    }

    bool GeminiProvider::getDefaultEnableStreaming() const
    {
        std::lock_guard<std::mutex> lock(mutex);
        return config.enableStreaming;
    }

    void GeminiProvider::setDefaultEnableStreaming(bool v)
    {
        std::lock_guard<std::mutex> lock(mutex);
        config.enableStreaming = v;
        ExtensionSettings::set("enableStreaming", v);
    }

    size_t GeminiProvider::writeCallback(char* ptr, size_t size, size_t count, void* userData)
    {
        ResponseBuffer* buffer = static_cast<ResponseBuffer*>(userData);
        size_t totalSize = size * count;
        buffer->data.append(ptr, totalSize);

        if (buffer->isStreaming && buffer->streamingCallback)
        {
            // Process streaming data for Gemini format (SSE lines starting with "data: ")
            buffer->streamBuffer.append(ptr, totalSize);

            size_t pos = 0;
            while ((pos = buffer->streamBuffer.findFirstOf('\n')) != String::InvalidIndex)
            {
                String line = buffer->streamBuffer.substring(0, pos);
                buffer->streamBuffer.removeRange(0, pos + 1);

                if (!line.isEmpty())
                {
                    // Expect lines like: "data: {json}"
                    if (line.findLast("data: ", 0) == 0)
                    {
                        line.removeRange(0, 6);
                    }

                    try
                    {
                        // Parse the JSON chunk
                        auto json = nlohmann::json::parse(line);

                        // Extract content from Gemini response format
                        if (json.contains("candidates") && json["candidates"].is_array() && !json["candidates"].empty())
                        {
                            auto const& candidate = json["candidates"][0];

                            if (candidate.contains("content") && candidate["content"].contains("parts"))
                            {
                                auto const& parts = candidate["content"]["parts"];
                                if (parts.is_array() && !parts.empty())
                                {
                                    auto const& firstPart = parts[0];
                                    if (firstPart.contains("text") && firstPart["text"].is_string())
                                    {
                                        LlmStreamingChunk chunk;
                                        chunk.content = firstPart["text"].get<String>();
                                        chunk.isComplete = false;

                                        // Accumulate for inspector "Parsed" view
                                        if (!chunk.content.isEmpty())
                                        {
                                            buffer->aggregatedText += chunk.content;
                                        }

                                        // Mark completion when Gemini signals finishReason
                                        if (candidate.contains("finishReason"))
                                        {
                                            chunk.isComplete = true;
                                        }

                                        buffer->streamingCallback(chunk);
                                    }
                                }
                            }
                        }
                    }
                    catch (std::exception const& e)
                    {
                        MOSAIC_LOG_WARNING("AI.Gemini", "Failed to parse streaming chunk: {}", e.what());
                    }
                }
            }
        }

        return totalSize;
    }

    LlmStreamingChunk GeminiProvider::parseStreamingChunk(String const& chunk)
    {
        LlmStreamingChunk result;

        try
        {
            // Parse JSON chunk to extract content
            auto json = nlohmann::json::parse(chunk);

            if (json.contains("candidates") && json["candidates"].is_array() && !json["candidates"].empty())
            {
                auto const& candidate = json["candidates"][0];
                if (candidate.contains("content") && candidate["content"].contains("parts"))
                {
                    auto const& parts = candidate["content"]["parts"];

                    if (parts.is_array() && !parts.empty())
                    {
                        auto const& firstPart = parts[0];
                        if (firstPart.contains("text") && firstPart["text"].is_string())
                        {
                            result.content = firstPart["text"].get<String>();
                            result.isComplete = candidate.contains("finishReason");
                        }
                    }
                }
            }
        }
        catch (std::exception const&)
        {
            // Parse error - return empty chunk
            result.content = "";
            result.isComplete = false;
        }

        return result;
    }

    String GeminiProvider::getModelsUrl() const
    {
        LlmConfiguration current = getConfiguration();
        String base = config.endpoint;

        // Ensure base points to the models collection exactly once
        if (base.findFirst("/models") == String::InvalidIndex)
        {
            if (!base.isEmpty() && base.back() != '/')
            {
                base += '/';
            }
            base += "models";
        }
        else
        {
            if (!base.isEmpty() && base.back() == '/')
            {
                base.removeLast();
            }
        }

        return base + "?key=" + current.apiKey;
    }

    String GeminiProvider::getGenerateContentUrl() const
    {
        LlmConfiguration current = getConfiguration();
        String endpoint;
        bool hasQuery = false;
        if (current.enableStreaming)
        {
            endpoint = current.model + ":streamGenerateContent";
            endpoint += "?alt=sse";
            hasQuery = true;
        }
        else
        {
            endpoint = current.model + ":generateContent";
        }

        String url = buildApiUrl(endpoint);
        url += hasQuery ? "&key=" : "?key=";
        url += current.apiKey;
        return url;
    }

    String GeminiProvider::buildApiUrl(String const& endpoint) const
    {
        String baseUrl = config.endpoint;
        if (baseUrl.back() != '/')
        {
            baseUrl += '/';
        }
        return baseUrl + endpoint;
    }
}
