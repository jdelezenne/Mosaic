#include "RemoteControlModule.hpp"
#include "RemoteControlServer.hpp"

#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/Services/NotificationService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include <cstdlib>

namespace Mosaic
{
    namespace
    {
        std::unique_ptr<RemoteControlServer> globalServer;
    }

    bool RemoteControlModule::initialize()
    {
        bool const enabled = Mosaic::ExtensionSettings::tryGet<bool>("Mosaic.Service.RemoteControl", "remote/enabled", false);
        if (!enabled)
        {
            return true;
        }

        const char* bindEnv = std::getenv("MOSAIC_RC_BIND");
        String bindHost = (bindEnv != nullptr && bindEnv[0] != '\0') ? String(bindEnv) : String("127.0.0.1");
        int const port = Mosaic::ExtensionSettings::tryGet<int>("Mosaic.Service.RemoteControl", "remote/port", 51234);
        int const maxConns = Mosaic::ExtensionSettings::tryGet<int>("Mosaic.Service.RemoteControl", "remote/maxConnections", 0);
        RemoteControlOptions options;
        options.port = port;
        options.maxConnections = maxConns;
        globalServer = std::make_unique<RemoteControlServer>(bindHost, options);
        globalServer->setAllowedOrigins({"*"});
        if (!globalServer->start())
        {
            if (auto* ns = tryGetService<NotificationService>())
            {
                ns->showError("Failed to start remote control server");
            }

            return false;
        }
        return true;
    }

    void RemoteControlModule::finalize()
    {
        if (globalServer)
        {
            globalServer->stop();
            globalServer.reset();
        }
    }
}

MOSAIC_MODULE(Mosaic::RemoteControlModule, RemoteControlModule)
