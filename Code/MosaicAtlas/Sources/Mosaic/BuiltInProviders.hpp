#pragma once

namespace Mosaic
{
    class GameDocumentProvider : public DocumentViewProvider
    {
    private:
        SystemService* systemService;
        ExtensionService* extensionService;

    public:
        explicit GameDocumentProvider(SystemService* systemService, ExtensionService* extensionService)
            : systemService(systemService)
            , extensionService(extensionService)
        {
        }

        // ViewProvider interface
        Vector<DocumentViewTypeInfo> getViews() const override;
    };

    // Game content document provider opens a container (e.g., WAD) into a tabular content view
    class GameContentDocumentProvider : public DocumentViewProvider
    {
    private:
        SystemService* systemService;
        ExtensionService* extensionService;

    public:
        explicit GameContentDocumentProvider(SystemService* systemService, ExtensionService* extensionService)
            : systemService(systemService)
            , extensionService(extensionService)
        {
        }

        Vector<DocumentViewTypeInfo> getViews() const override
        {
            DocumentViewTypeInfo info;
            info.id = "document.gamecontent";
            info.title = "Game Content";
            info.icon = "📦";
            info.category = ViewCategory::Document;
            info.description = "View game content bundles";
            return {info};
        }
    };
}
