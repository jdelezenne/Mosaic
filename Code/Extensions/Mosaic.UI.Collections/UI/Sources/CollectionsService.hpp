#pragma once

#include "SearchTypes.hpp"

namespace Mosaic
{
    enum class CollectionType
    {
        Collection,
        SmartCollection,
    };

    struct CollectionItem final
    {
        String id;
        String name;
        String icon;
        CollectionType type = CollectionType::Collection;

        // Collection
        Vector<String> paths;

        // SmartCollection
        Mosaic::Files::SearchRequest query;
    };

    class CollectionsService final
    {
    private:
        Vector<CollectionItem> items;
        String storageFilePath;

    public:
        CollectionsService() = default;
        ~CollectionsService() = default;

        Vector<CollectionItem> const& getAll() const
        {
            return items;
        }

        void addCollection(String name);
        void addSmartCollection(String name);

        void removeById(String const& id);
        void rename(String const& id, String name);

        void setIcon(String const& id, String icon);
        void setSmartQuery(String const& id, Mosaic::Files::SearchRequest const& request);

        void load();
        void save() const;

        String const& getStorageFilePath() const
        {
            return storageFilePath;
        }

        void setStorageFilePath(String path)
        {
            storageFilePath = std::move(path);
        }

    public:
        bool nameExists(String const& name) const;
        void addFilesToCollection(String const& id, Vector<String> const& paths);
    };
}
