#include "CollectionsUIModule.hpp"
#include "CollectionsService.hpp"

#include "Mosaic/Core/DirectoryUtilities.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

namespace Mosaic
{
    bool CollectionsUIModule::initialize()
    {
        auto service = std::make_unique<CollectionsService>();
        String const filePath = DirectoryUtilities::getAppDataSubdirectory(String(MOSAIC_EXTENSION_NAME) + "/collections.json", "Mosaic");
        service->setStorageFilePath(filePath);
        service->load();
        ServiceContainer::get().registerService(std::move(service));
        return true;
    }

    void CollectionsUIModule::finalize()
    {
        auto s = tryGetService<CollectionsService>();
        if (s != nullptr)
        {
            s->save();
        }
        ServiceContainer::get().unregisterService<CollectionsService>();
    }
}

MOSAIC_MODULE(Mosaic::CollectionsUIModule, CollectionsUIModule)
