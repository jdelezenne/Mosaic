#pragma once

#include "Mosaic/Core/HashMap.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"

namespace Mosaic
{
    class Module
    {
    protected:
        Module() = default;

    public:
        virtual ~Module() = default;

        virtual bool initialize() = 0;
        virtual void finalize() = 0;
    };

    using CreateModuleFunction = Module* (*)();

    class StaticModuleRegistry
    {
    public:
        static StaticModuleRegistry& get();

        void registerModule(String const& name, CreateModuleFunction createFunction);
        void unregisterModule(String const& name);

        Vector<String> getModuleNames() const;
        Module* createModule(String const& name) const;

    private:
        struct ModuleEntry
        {
            String name;
            CreateModuleFunction createFunction = nullptr;
        };

        HashMap<String, ModuleEntry> modules;
    };
}

#define MOSAIC_MODULE(moduleType, moduleName)                              \
    namespace                                                              \
    {                                                                      \
        static Mosaic::Module* CreateModule()                               \
        {                                                                  \
            return new moduleType();                                       \
        }                                                                  \
        struct moduleName##Registrar                                        \
        {                                                                  \
            moduleName##Registrar()                                        \
            {                                                              \
                Mosaic::StaticModuleRegistry::get().registerModule(        \
                    #moduleName, CreateModule);                            \
            }                                                              \
            ~moduleName##Registrar()                                       \
            {                                                              \
                Mosaic::StaticModuleRegistry::get().unregisterModule(      \
                    #moduleName);                                          \
            }                                                              \
        };                                                                 \
        static moduleName##Registrar MOSAIC_CONCAT(                         \
            moduleName##Registrar, __LINE__);                               \
    }
