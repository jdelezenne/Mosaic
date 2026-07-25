#pragma once

#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Network/HttpClient.hpp"
#include "Mosaic/Network/Url.hpp"
#include <nlohmann/json.hpp>

namespace Mosaic::Services
{
    /// @brief Result of initiating a device authorization flow
    struct DeviceCodeInfo final
    {
        String deviceCode;
        String userCode;
        String verificationUri;
        int expiresInSeconds = 0;
        int pollIntervalSeconds = 5;
    };

    /// @brief Tokens returned by OAuth provider
    struct OAuthTokens final
    {
        String accessToken;
        String refreshToken;
        String tokenType;
        int expiresInSeconds = 0;
        String scope;
    };

    /// @brief Descriptor for a device flow OAuth2 provider
    struct DeviceFlowProvider final
    {
        String deviceCodeUrl;
        String tokenUrl;
        String clientId;
        String scopes;  // space-delimited
    };

    /// @brief Minimal helper for OAuth2 Device Code flow over Mosaic HttpClient
    class OAuthDeviceFlow final
    {
    public:
        explicit OAuthDeviceFlow(DeviceFlowProvider provider)
            : provider(std::move(provider))
        {
        }

        bool start(DeviceCodeInfo& outInfo)
        {
            Network::HttpClient client("");
            client.setDefaultHeader("Accept", "application/json");

            String const body =
                "client_id=" + Network::UrlUtilities::urlEncode(provider.clientId) +
                "&scope=" + Network::UrlUtilities::urlEncode(provider.scopes);

            auto response = client.request(Network::HttpRequest{
                .url = provider.deviceCodeUrl,
                .method = "POST",
                .headers = {{"Content-Type", "application/x-www-form-urlencoded"}},
                .body = body,
            });

            if (!response.success() || !response.isJson())
            {
                return false;
            }

            try
            {
                auto json = nlohmann::json::parse(response.body);
                outInfo.deviceCode = json.value("device_code", "");
                outInfo.userCode = json.value("user_code", "");
                outInfo.verificationUri = json.value("verification_uri", "");
                outInfo.expiresInSeconds = json.value("expires_in", 0);
                outInfo.pollIntervalSeconds = json.value("interval", 5);
                return !outInfo.deviceCode.isEmpty() && !outInfo.userCode.isEmpty() && !outInfo.verificationUri.isEmpty();
            }
            catch (...)
            {
                return false;
            }
        }

        bool pollForToken(String const& deviceCode, OAuthTokens& outTokens)
        {
            Network::HttpClient client("");
            client.setDefaultHeader("Accept", "application/json");

            String const body =
                "client_id=" + Network::UrlUtilities::urlEncode(provider.clientId) +
                "&device_code=" + Network::UrlUtilities::urlEncode(deviceCode) +
                "&grant_type=urn:ietf:params:oauth:grant-type:device_code";

            auto response = client.request(Network::HttpRequest{
                .url = provider.tokenUrl,
                .method = "POST",
                .headers = {{"Content-Type", "application/x-www-form-urlencoded"}},
                .body = body,
            });

            if (!response.success() || !response.isJson())
            {
                return false;
            }

            try
            {
                auto json = nlohmann::json::parse(response.body);
                outTokens.accessToken = json.value("access_token", "");
                outTokens.refreshToken = json.value("refresh_token", "");
                outTokens.tokenType = json.value("token_type", "");
                outTokens.expiresInSeconds = json.value("expires_in", 0);
                if (json.contains("scope"))
                {
                    if (json["scope"].is_array())
                    {
                        String combined;
                        for (auto const& s : json["scope"])
                        {
                            if (!combined.isEmpty())
                            {
                                combined += ' ';
                            }
                            combined += s.get<String>();
                        }

                        outTokens.scope = combined;
                    }
                    else
                    {
                        outTokens.scope = json.value("scope", "");
                    }
                }
                return !outTokens.accessToken.isEmpty();
            }
            catch (...)
            {
                return false;
            }
        }

    private:
        DeviceFlowProvider provider;
    };
}
