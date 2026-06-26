#include "Mosaic/Extensions/Module.hpp"

#include <mutex>

namespace Mosaic
{
    static StaticModuleRegistry* g_staticModuleRegistryInstance = nullptr;
    static std::mutex g_staticModuleRegistryMutex;

    StaticModuleRegistry& StaticModuleRegistry::get()
    {
        std::lock_guard<std::mutex> const lock(g_staticModuleRegistryMutex);
        if (g_staticModuleRegistryInstance == nullptr)
        {
            g_staticModuleRegistryInstance = new StaticModuleRegistry();
        }
        return *g_staticModuleRegistryInstance;
    }

    void StaticModuleRegistry::registerModule(String const& name, CreateModuleFunction createFunction)
    {
        if (name.isEmpty() || createFunction == nullptr)
        {
            return;
        }

        modules[name] = ModuleEntry{name, createFunction};
    }

    void StaticModuleRegistry::unregisterModule(String const& name)
    {
        modules.remove(name);
    }

    Vector<String> StaticModuleRegistry::getModuleNames() const
    {
        Vector<String> names;
        names.reserve(modules.getCount());
        for (auto const& pair : modules)
        {
            names.append(pair.first);
        }
        return names;
    }

    Module* StaticModuleRegistry::createModule(String const& name) const
    {
        auto const iter = modules.find(name);
        if (iter == modules.end())
        {
            return nullptr;
        }
        return iter->second.createFunction != nullptr ? iter->second.createFunction() : nullptr;
    }
}
