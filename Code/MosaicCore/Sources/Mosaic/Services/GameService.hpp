#pragma once

#include "Mosaic/Extensions/ExtensionService.hpp"
#include "Mosaic/Providers/GameProvider.hpp"

namespace Mosaic
{
    // Simple facade over ExtensionService to query GameProviders
    class GameService final
    {
    private:
        ExtensionService* extensionService = nullptr;

    public:
        explicit GameService(ExtensionService* extensions)
            : extensionService(extensions)
        {
        }

        Vector<GameProvider*> getGameProviders() const
        {
            if (extensionService == nullptr)
            {
                return {};
            }
            Vector<Provider*> const providers = extensionService->getProviders("game");
            Vector<GameProvider*> result;
            result.reserve(providers.getCount());

            for (Provider* p : providers)
            {
                if (auto* gp = dynamic_cast<GameProvider*>(p))
                {
                    result.append(gp);
                }
            }

            return result;
        }

        GameDetectionResult detect(String const& folderPath) const
        {
            GameDetectionResult best;
            best.detected = false;
            if (extensionService == nullptr)
            {
                return best;
            }
            Vector<GameProvider*> const providers = const_cast<GameService*>(this)->getGameProviders();

            for (GameProvider* provider : providers)
            {
                if (provider == nullptr)
                {
                    continue;
                }
                GameDetectionResult const result = provider->detectInFolder(folderPath);
                if (result.detected)
                {
                    // For now first positive wins; future: scoring
                    return result;
                }
            }

            return best;
        }
    };
}
