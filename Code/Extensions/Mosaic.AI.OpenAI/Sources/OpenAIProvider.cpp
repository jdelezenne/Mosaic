#include "OpenAIProvider.hpp"

#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"

#include <chrono>
#include <fstream>

namespace Mosaic
{
    namespace
    {
        // Simple base64 encoding for small files
        static String base64Encode(Vector<unsigned char> const& data)
        {
            static char const* table =
                "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
            String out;
            size_t i = 0;
            unsigned char a3[3];
            unsigned char a4[4];

            for (unsigned char c : data)
            {
                a3[i++] = c;
                if (i == 3)
                {
                    a4[0] = (a3[0] & 0xfc) >> 2;
                    a4[1] = ((a3[0] & 0x03) << 4) + ((a3[1] & 0xf0) >> 4);
                    a4[2] = ((a3[1] & 0x0f) << 2) + ((a3[2] & 0xc0) >> 6);
                    a4[3] = a3[2] & 0x3f;

                    for (i = 0; i < 4; ++i)
                        out += table[a4[i]];
                    i = 0;
                }
            }

            if (i)
            {
                for (size_t j = i; j < 3; ++j)
                    a3[j] = '\0';
                a4[0] = (a3[0] & 0xfc) >> 2;
                a4[1] = ((a3[0] & 0x03) << 4) + ((a3[1] & 0xf0) >> 4);
                a4[2] = ((a3[1] & 0x0f) << 2) + ((a3[2] & 0xc0) >> 6);
                a4[3] = a3[2] & 0x3f;
                for (size_t j = 0; j < i + 1; ++j)
                    out += table[a4[j]];
                while ((i++ < 3))
                    out += '=';
            }

            return out;
        }

        static Vector<unsigned char> readFileBytes(String const& path)
        {
            std::ifstream file(std::string(path), std::ios::binary);
            if (!file)
                return {};
            Vector<unsigned char> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
            return bytes;
        }

        static String detectMimeType(String const& path)
        {
            auto dot = path.findLastOf('.');
            String ext = (dot != String::InvalidIndex) ? String(path.substring(dot + 1)) : String();

            for (auto& c : ext)
                c = (char)tolower(c);
            if (ext == "png")
                return "image/png";
            if (ext == "jpg" || ext == "jpeg")
                return "image/jpeg";
            if (ext == "webp")
                return "image/webp";
            if (ext == "bmp")
                return "image/bmp";
            if (ext == "gif")
                return "image/gif";
            return "application/octet-stream";
        }

        String parseNonStreamingResponse(nlohmann::json const& json, String& responseId)
        {
            // OpenAI Responses API non-streaming: extract concatenated output_text
            if (json.contains("id") && json["id"].is_string())
            {
                responseId = json["id"].get<String>();
            }
            // Try common locations for output text
            if (json.contains("output_text"))
            {
                if (json["output_text"].is_string())
                    return json["output_text"].get<String>();
            }

            if (json.contains("output") && json["output"].is_array())
            {
                String aggregated;
                for (auto const& item : json["output"])
                {
                    if (item.contains("content") && item["content"].is_array())
                    {
                        for (auto const& part : item["content"])
                        {
                            if (part.contains("type") && part["type"] == "output_text" && part.contains("text"))
                            {
                                aggregated += part["text"].get<String>();
                            }
                        }
                    }
                }
                if (!aggregated.isEmpty())
                    return aggregated;
            }

            return "";
        }

        nlohmann::json buildResponsesPayload(
            Vector<Message> const& history,
            String const& model,
            String const& instructions,
            bool enableStreaming)
        {
            nlohmann::json payload;
            payload["model"] = model;
            if (!instructions.isEmpty())
            {
                payload["instructions"] = instructions;
            }

            if (enableStreaming)
            {
                payload["stream"] = true;
            }

            // Build input as an array of role/content blocks
            nlohmann::json inputs = nlohmann::json::array();

            for (auto const& msg : history)
            {
                nlohmann::json content = nlohmann::json::array();
                bool const isAssistant = (msg.role == "assistant");
                if (!msg.text.isEmpty())
                {
                    if (isAssistant)
                    {
                        content.push_back({{"type", "output_text"}, {"text", msg.text}});
                    }
                    else
                    {
                        content.push_back({{"type", "input_text"}, {"text", msg.text}});
                    }
                }
                for (auto const& imagePath : msg.imageFilePaths)
                {
                    auto bytes = readFileBytes(imagePath);

                    if (bytes.isEmpty())
                        continue;
                    String mime = detectMimeType(imagePath);
                    String b64 = base64Encode(bytes);
                    String dataUrl = String("data:") + mime + ";base64," + b64;
                    nlohmann::json imagePart;
                    imagePart["type"] = "input_image";
                    // Responses API expects image_url to be a string URL (data URL supported)
                    imagePart["image_url"] = dataUrl;

                    if (!isAssistant) // only users attach images
                    {
                        content.push_back(std::move(imagePart));
                    }
                }

                // Fallback to text-only empty to avoid invalid content
                if (content.empty())
                {
                    // Skip empty assistant messages entirely; include empty user part as blank text
                    if (isAssistant)
                    {
                        // Do not push an empty assistant content
                        continue;
                    }
                    content.push_back({{"type", "input_text"}, {"text", ""}});
                }

                inputs.push_back({{"role", msg.role}, {"content", content}});
            }
            payload["input"] = inputs;
            return payload;
        }

        static String getBaseUrlFromEndpoint(String const& endpoint)
        {
            // endpoint like https://api.openai.com/v1/responses → return https://api.openai.com
            auto pos = endpoint.findFirst("/v1/");
            if (pos != String::InvalidIndex)
                return endpoint.substring(0, pos);
            return endpoint;
        }

        static LlmCapability determineModelCapabilities(String const& modelId)
        {
            LlmCapability capabilities = LlmCapability::None;
            String lowerModelId = modelId;
            std::transform(lowerModelId.begin(), lowerModelId.end(), lowerModelId.begin(), ::tolower);

            // GPT models - text generation, some with vision and function calling
            if (lowerModelId.findFirst("gpt") == 0)
            {
                capabilities |= LlmCapability::Text;

                // Vision capabilities for newer models
                if (lowerModelId.findFirst("gpt-4o") != String::InvalidIndex ||
                    lowerModelId.findFirst("gpt-4-turbo") != String::InvalidIndex ||
                    lowerModelId.findFirst("gpt-4-vision") != String::InvalidIndex)
                {
                    capabilities |= LlmCapability::Vision;
                }

                // Function calling for most GPT models
                if (lowerModelId.findFirst("gpt-3.5-turbo") != String::InvalidIndex ||
                    lowerModelId.findFirst("gpt-4") != String::InvalidIndex)
                {
                    capabilities |= LlmCapability::FunctionCalling;
                }
            }
            // DALL-E models - image generation
            else if (lowerModelId.findFirst("dall-e") != String::InvalidIndex ||
                     lowerModelId.findFirst("gpt-image") != String::InvalidIndex)
            {
                capabilities |= LlmCapability::ImageGeneration;
            }
            // TTS models - text to speech
            else if (lowerModelId.findFirst("tts") != String::InvalidIndex)
            {
                capabilities |= LlmCapability::TextToSpeech;
            }
            // Whisper models - speech to text
            else if (lowerModelId.findFirst("whisper") != String::InvalidIndex)
            {
                capabilities |= LlmCapability::SpeechToText;
            }
            // Embedding models
            else if (lowerModelId.findFirst("embedding") != String::InvalidIndex ||
                     lowerModelId.findFirst("text-embedding") != String::InvalidIndex)
            {
                capabilities |= LlmCapability::Embedding;
            }
            // Moderation models
            else if (lowerModelId.findFirst("moderation") != String::InvalidIndex)
            {
                capabilities |= LlmCapability::Moderation;
            }

            return capabilities;
        }

        static String buildImagesGenerationsUrl(String const& endpoint)
        {
            String base = getBaseUrlFromEndpoint(endpoint);
            if (!base.isEmpty() && base.back() == '/')
                base.removeLast();
            return base + "/v1/images/generations";
        }
    }

    MOSAIC_REGISTER_TYPE_INFO(OpenAIProvider)
    OpenAIProvider::OpenAIProvider()
    {
        config.endpoint = "https://api.openai.com/v1/responses";
        config.enableStreaming = true;
    }

    OpenAIProvider::~OpenAIProvider()
    {
        finalize();
    }

    bool OpenAIProvider::initialize()
    {
        if (initialized.load())
        {
            return true;
        }

        MOSAIC_LOG_INFO("AI.OpenAI", "Initializing OpenAI provider");
        initialized.store(true);
        return true;
    }

    void OpenAIProvider::finalize()
    {
        if (!initialized.load())
        {
            return;
        }

        MOSAIC_LOG_INFO("AI.OpenAI", "Finalizing OpenAI provider");
        cancelRequest();
        initialized.store(false);
    }

    bool OpenAIProvider::configure(LlmConfiguration const& newConfig)
    {
        if (!validateConfiguration(newConfig))
        {
            return false;
        }

        std::lock_guard<std::mutex> lock(mutex);
        config = newConfig;
        MOSAIC_LOG_INFO("AI.OpenAI", "Configuration updated");
        return true;
    }

    LlmConfiguration OpenAIProvider::getConfiguration() const
    {
        std::lock_guard<std::mutex> lock(mutex);
        LlmConfiguration snapshot = config;
        // Load persisted settings from this provider's scope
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

    bool OpenAIProvider::validateConfiguration(LlmConfiguration const& config) const
    {
        return !config.apiKey.isEmpty() && !config.endpoint.isEmpty();
    }

    void OpenAIProvider::requestModels(ModelListCallback callback)
    {
        if (!callback)
            return;

        LlmConfiguration current = getConfiguration();
        String apiKey = current.apiKey;
        String endpoint = current.endpoint;

        if (apiKey.isEmpty())
        {
            callback({false, "API key not configured"}, {});
            return;
        }

        // Run in background thread
        std::thread([this, callback, apiKey, endpoint]()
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

                            struct curl_slist* headers = nullptr;
                            String auth = "Authorization: Bearer " + apiKey;
                            headers = curl_slist_append(headers, auth.asPointer());

                            curl_easy_setopt(curl, CURLOPT_URL, modelsUrl.asPointer());
                            curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
                            curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeCallback);
                            curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
                            curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);

                            CURLcode res = curl_easy_perform(curl);
                            curl_slist_free_all(headers);
                            curl_easy_cleanup(curl);

                            if (res == CURLE_OK)
                            {
                                auto json = nlohmann::json::parse(response.data);
                                if (json.contains("data") && json["data"].is_array())
                                {
                                    for (auto const& model : json["data"])
                                    {
                                        if (model.contains("id") && model["id"].is_string())
                                        {
                                            String modelId = model["id"].get<String>();

                                            LlmModel llmModel;
                                            llmModel.id = modelId;
                                            llmModel.name = modelId;

                                            if (model.contains("owned_by") && model["owned_by"].is_string())
                                            {
                                                llmModel.description = model["owned_by"].get<String>();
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

    void OpenAIProvider::sendMessage(
        String const& message,
        String const& instructions,
        String const& conversationId,
        MessageCallback callback,
        LoggingCallback loggingCallback)
    {
        Vector<Message> history;
        history.append({"user", message});

        sendMessageWithHistory(history, instructions, conversationId, callback, loggingCallback);
    }

    void OpenAIProvider::sendMessageWithHistory(
        Vector<Message> const& history,
        String const& instructions,
        String const& conversationId,
        MessageCallback callback,
        LoggingCallback loggingCallback)
    {
        sendMessageWithHistoryStreaming(history, instructions, conversationId, nullptr, callback, loggingCallback);
    }

    void OpenAIProvider::sendMessageStreaming(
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

    void OpenAIProvider::sendMessageWithHistoryStreaming(
        Vector<Message> const& history,
        String const& instructions,
        String const& conversationId,
        StreamingCallback streamingCallback,
        MessageCallback completionCallback,
        LoggingCallback loggingCallback)
    {
        LlmConfiguration current = getConfiguration();
        String apiKey = current.apiKey;
        String endpoint = current.endpoint;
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
        currentRequest->requestThread = std::thread(
            [=, this]()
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

                    // Route based on operation type
                    String body;
                    String url;
                    nlohmann::json payload;
                    bool isImageOperation = (config.operation == LlmOperation::Generate ||
                                             config.operation == LlmOperation::Edit ||
                                             config.operation == LlmOperation::Variation);

                    if (config.operation == LlmOperation::Generate)
                    {
                        // Use Images API for generation
                        String prompt;
                        for (auto it = history.rbegin(); it != history.rend(); ++it)
                        {
                            if (it->role == "user")
                            {
                                prompt = it->text;
                                break;
                            }
                        }
                        if (prompt.isEmpty())
                            prompt = "";
                        payload["model"] = model;
                        payload["prompt"] = prompt;
                        payload["n"] = 1;
                        payload["size"] = "1024x1024";
                        body = payload.dump();
                        url = buildImagesGenerationsUrl(endpoint);
                    }
                    else if (config.operation == LlmOperation::Edit)
                    {
                        // Use Images API for editing (would need image input)
                        String prompt;
                        for (auto it = history.rbegin(); it != history.rend(); ++it)
                        {
                            if (it->role == "user")
                            {
                                prompt = it->text;
                                break;
                            }
                        }
                        if (prompt.isEmpty())
                            prompt = "";
                        payload["model"] = model;
                        payload["prompt"] = prompt;
                        payload["n"] = 1;
                        // Note: Edit operation would need mask and image parameters
                        body = payload.dump();
                        url = buildImagesGenerationsUrl(endpoint);
                    }
                    else if (config.operation == LlmOperation::Variation)
                    {
                        // Use Images API for variation (would need image input)
                        payload["model"] = model;
                        payload["n"] = 1;
                        // Note: Variation operation would need image parameter
                        body = payload.dump();
                        url = buildImagesGenerationsUrl(endpoint);
                    }
                    else
                    {
                        // Default to chat/completion using Responses API
                        payload = buildResponsesPayload(history, config.model, instructions, enableStreaming);
                        body = payload.dump();
                        url = endpoint;
                    }

                    // Setup request
                    ResponseBuffer responseBuffer;
                    responseBuffer.isStreaming = enableStreaming;
                    responseBuffer.streamingCallback = streamingCallback;
                    responseBuffer.loggingCallback = loggingCallback;

                    struct curl_slist* headers = nullptr;
                    String auth = "Authorization: Bearer " + apiKey;
                    headers = curl_slist_append(headers, "Content-Type: application/json");
                    headers = curl_slist_append(headers, auth.asPointer());

                    if (enableStreaming)
                    {
                        headers = curl_slist_append(headers, "Accept: text/event-stream");
                    }

                    curl_easy_setopt(curl, CURLOPT_URL, url.asPointer());
                    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
                    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.asPointer());
                    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeCallback);
                    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &responseBuffer);
                    // Allow longer processing for image+text requests and streaming
                    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 120L);
                    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 15L);

                    // Log request
                    if (loggingCallback)
                    {
                        LlmApiLogEntry logEntry;
                        auto now = std::chrono::steady_clock::now();
                        auto duration = now.time_since_epoch();
                        logEntry.timeSec = std::chrono::duration_cast<std::chrono::duration<double>>(duration).count();
                        logEntry.endpointName = isImageOperation ? "images/generations" : "responses";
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
                        if (isImageOperation)
                        {
                            // Parse Images API response (URL format)
                            auto json = nlohmann::json::parse(responseBuffer.data);
                            if (json.contains("error"))
                            {
                                if (json["error"].is_string())
                                    result.error = json["error"].get<String>();
                                else if (json["error"].contains("message"))
                                    result.error = json["error"]["message"].get<String>();
                            }
                            else if (json.contains("data") && json["data"].is_array() && !json["data"].empty())
                            {
                                auto const& item = json["data"][0];
                                if (item.contains("url") && item["url"].is_string())
                                {
                                    response = item["url"].get<String>();
                                    result.success = true;
                                }
                                else
                                {
                                    result.error = "No image URL in response";
                                }
                            }
                            else
                            {
                                result.error = "Invalid images response";
                            }

                            if (loggingCallback)
                            {
                                LlmApiLogEntry logEntry;
                                auto now = std::chrono::steady_clock::now();
                                auto duration = now.time_since_epoch();
                                logEntry.timeSec = std::chrono::duration_cast<std::chrono::duration<double>>(duration).count();
                                logEntry.endpointName = "images/generations";
                                logEntry.model = model;
                                logEntry.responseJson = json.dump(2);
                                logEntry.responseBytes = responseBuffer.data.getCount();
                                logEntry.parsedText = response;
                                logEntry.status = result.success ? "OK" : result.error;
                                loggingCallback(logEntry);
                            }
                        }
                        else if (!enableStreaming)
                        {
                            // Parse non-streaming response
                            auto json = nlohmann::json::parse(responseBuffer.data);
                            if (json.contains("error"))
                            {
                                if (json["error"].is_string())
                                    result.error = json["error"].get<String>();
                                else if (json["error"].contains("message"))
                                    result.error = json["error"]["message"].get<String>();
                            }
                            if (result.error.isEmpty())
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
                                logEntry.endpointName = "responses";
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
                            // Streaming was handled in writeCallback
                            result.success = true;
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

    void OpenAIProvider::cancelRequest()
    {
        requestCancelled.store(true);

        if (currentRequest && currentRequest->requestThread.joinable())
        {
            currentRequest->requestThread.join();
        }
        currentRequest.reset();
    }

    bool OpenAIProvider::supportsStreaming() const
    {
        return true;
    }

    String OpenAIProvider::getDefaultModel() const
    {
        std::lock_guard<std::mutex> lock(mutex);
        String saved = ExtensionSettings::get<String>("model");
        return saved.isEmpty() ? config.model : saved;
    }

    void OpenAIProvider::setDefaultModel(String const& m)
    {
        std::lock_guard<std::mutex> lock(mutex);
        config.model = m;
        ExtensionSettings::set("model", m);
    }

    bool OpenAIProvider::getDefaultEnableStreaming() const
    {
        std::lock_guard<std::mutex> lock(mutex);
        bool s = ExtensionSettings::get<bool>("enableStreaming");
        return s;
    }

    void OpenAIProvider::setDefaultEnableStreaming(bool v)
    {
        std::lock_guard<std::mutex> lock(mutex);
        config.enableStreaming = v;
        ExtensionSettings::set("enableStreaming", v);
    }

    size_t OpenAIProvider::writeCallback(char* ptr, size_t size, size_t count, void* userData)
    {
        ResponseBuffer* buffer = static_cast<ResponseBuffer*>(userData);
        size_t totalSize = size * count;
        buffer->data.append(ptr, totalSize);

        if (buffer->isStreaming && buffer->streamingCallback)
        {
            // Process streaming data (Responses API SSE)
            buffer->streamBuffer.append(ptr, totalSize);

            size_t pos = 0;
            while ((pos = buffer->streamBuffer.findFirstOf('\n')) != String::InvalidIndex)
            {
                String line = buffer->streamBuffer.substring(0, pos);
                buffer->streamBuffer.removeRange(0, pos + 1);

                if (!line.isEmpty() && line.findFirst("data: ") == 0)
                {
                    String jsonData = line.substring(6); // Remove "data: "

                    if (jsonData == "[DONE]")
                    {
                        // End of stream
                        LlmStreamingChunk chunk;
                        chunk.content = "";
                        chunk.isComplete = true;
                        buffer->streamingCallback(chunk);
                    }
                    else
                    {
                        try
                        {
                            // Parse the JSON chunk
                            auto json = nlohmann::json::parse(jsonData);
                            LlmStreamingChunk out;
                            // Track response id if present
                            if (json.contains("id") && json["id"].is_string())
                            {
                                out.responseId = json["id"].get<String>();
                            }
                            // Responses API may use nested delta formats
                            // Case 1: {"type":"response.output_text.delta","delta":"..."}
                            if (json.contains("type") && json["type"].is_string())
                            {
                                String t = json["type"].get<String>();
                                if ((t == "response.output_text.delta" || t == "output_text.delta") && json.contains("delta"))
                                {
                                    if (json["delta"].is_string())
                                        out.content = json["delta"].get<String>();
                                    else if (json["delta"].contains("text"))
                                        out.content = json["delta"]["text"].get<String>();
                                }
                                else if (t == "response.completed")
                                {
                                    out.content.removeAll();
                                    out.isComplete = true;
                                }
                            }
                            // Case 2: {"type":"response.delta","delta":{"type":"output_text.delta","text":"..."}}
                            if (out.content.isEmpty() && json.contains("delta") && json["delta"].is_object())
                            {
                                auto const& d = json["delta"];
                                if (d.contains("type") && d["type"].is_string() && d["type"].get<String>().findFirst("output_text.delta") != String::InvalidIndex)
                                {
                                    if (d.contains("text") && d["text"].is_string())
                                    {
                                        out.content = d["text"].get<String>();
                                    }
                                }
                            }
                            if (!out.content.isEmpty() || out.isComplete)
                            {
                                buffer->streamingCallback(out);
                            }
                        }
                        catch (std::exception const& e)
                        {
                            MOSAIC_LOG_WARNING("AI.OpenAI", "Failed to parse streaming chunk: {}", e.what());
                        }
                    }
                }
            }
        }

        return totalSize;
    }

    LlmStreamingChunk OpenAIProvider::parseStreamingChunk(String const& chunk)
    {
        LlmStreamingChunk result;

        try
        {
            if (chunk == "[DONE]")
            {
                result.content = "";
                result.isComplete = true;
                return result;
            }

            // Parse JSON chunk to extract content
            auto json = nlohmann::json::parse(chunk);

            if (json.contains("choices") && json["choices"].is_array() && !json["choices"].empty())
            {
                auto const& choice = json["choices"][0];
                if (choice.contains("delta") && choice["delta"].is_object())
                {
                    auto const& delta = choice["delta"];

                    if (delta.contains("content") && delta["content"].is_string())
                    {
                        result.content = delta["content"].get<String>();
                        result.isComplete = false;

                        // Extract response ID for conversation tracking
                        if (json.contains("id") && json["id"].is_string())
                        {
                            result.responseId = json["id"].get<String>();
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

    String OpenAIProvider::getModelsUrl() const
    {
        String baseUrl = config.endpoint;
        auto pos = baseUrl.findFirst("/v1/responses");
        if (pos != String::InvalidIndex)
        {
            return baseUrl.substring(0, pos) + "/v1/models";
        }
        return "https://api.openai.com/v1/models";
    }
}
