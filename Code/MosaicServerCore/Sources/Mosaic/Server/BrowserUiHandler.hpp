#pragma once

#include "Mosaic/Core/Common.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Server/HttpServer.hpp"

namespace Mosaic::Server
{
    class BrowserUiHandler
    {
    public:
        BrowserUiHandler() = default;
        ~BrowserUiHandler() = default;

        MOSAIC_NON_COPYABLE_NON_MOVABLE(BrowserUiHandler)

        void registerRoutes(HttpServer* server);

    private:
        HttpResponse marketplacePage(HttpRequest const& request);
        HttpResponse detailsPage(HttpRequest const& request);
        HttpResponse accountPage(HttpRequest const& request);
        HttpResponse verifyPage(HttpRequest const& request);
        HttpResponse createAccountPage(HttpRequest const& request);
        HttpResponse adminPage(HttpRequest const& request);
        String buildMarketplaceHtml() const;
        String buildDetailsHtml(String const& id) const;
        String buildAccountHtml() const;
        String buildVerifyHtml(String const& token) const;
        String buildCreateAccountHtml() const;

        // Shared layout
        String buildSharedStyles() const;
        String buildUserMenuScript() const;
        String buildHeaderHtml() const;
        String buildFooterHtml() const;
    };
}
