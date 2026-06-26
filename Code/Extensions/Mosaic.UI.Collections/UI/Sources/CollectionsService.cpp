#include "CollectionsService.hpp"

#include "Mosaic/Core/Logging.hpp"

#include <algorithm>
#include <fstream>

#include <nlohmann/json.hpp>

namespace Mosaic
{
    void CollectionsService::addCollection(String name)
    {
        CollectionItem item{
            .id = name,
            .name = std::move(name),
            .type = CollectionType::Collection,
        };
        items.pushBack(std::move(item));
    }

    void CollectionsService::addSmartCollection(String name)
    {
        CollectionItem item{
            .id = name,
            .name = std::move(name),
            .type = CollectionType::SmartCollection,
        };
        items.pushBack(std::move(item));
    }

    void CollectionsService::removeById(String const& id)
    {
        items.removeRange(std::remove_if(items.begin(), items.end(), [&](CollectionItem const& it)
                                         {
                                             return it.id == id;
                                         }),
                          items.end());
    }

    void CollectionsService::rename(String const& id, String name)
    {
        for (auto& it : items)
        {
            if (it.id == id)
            {
                it.name = std::move(name);
                break;
            }
        }
    }

    void CollectionsService::setIcon(String const& id, String icon)
    {
        for (auto& it : items)
        {
            if (it.id == id)
            {
                it.icon = std::move(icon);
                break;
            }
        }
    }

    void CollectionsService::load()
    {
        try
        {
            if (storageFilePath.isEmpty())
            {
                return;
            }

            Path path(storageFilePath);
            FileUtilities::createDirectories(path.parentPath());
            if (!FileUtilities::exists(path))
            {
                return;
            }

            if (FileUtilities::fileSize(path) == 0)
            {
                items.removeAll();
                return;
            }

            std::ifstream in(storageFilePath.stdString());
            if (!in)
            {
                return;
            }

            in >> std::ws;
            if (in.peek() == std::char_traits<char>::eof())
            {
                items.removeAll();
                return;
            }

            nlohmann::json j = nlohmann::json::parse(in, nullptr, false);
            if (j.is_discarded())
            {
                items.removeAll();
                return;
            }
            items.removeAll();

            for (auto const& it : j)
            {
                CollectionItem item;
                item.id = it.value("id", String());
                item.name = it.value("name", String());
                item.icon = it.value("icon", String());
                String type = it.value("type", String("collection"));
                item.type = (type == "smart") ? CollectionType::SmartCollection : CollectionType::Collection;
                if (item.type == CollectionType::Collection)
                {
                    item.paths = it.value("files", Vector<String>{});
                }
                else
                {
                    auto const& q = it["query"];
                    Mosaic::Files::SearchRequest req;
                    req.sourcePath = q.value("sourcePath", String());
                    req.includeSubfolders = q.value("includeSubfolders", true);
                    req.matchMode = (q.value("matchMode", 0) == 1) ? Mosaic::Files::SearchMatchMode::All : Mosaic::Files::SearchMatchMode::Any;

                    for (auto const& c : q["criteria"])
                    {
                        Mosaic::Files::SearchCriterion sc;
                        sc.field = static_cast<Mosaic::Files::SearchCriterion::Field>(c.value("field", 0));
                        sc.type = static_cast<Mosaic::Files::SearchCriterion::ValueType>(c.value("type", 0));
                        sc.op = static_cast<Mosaic::Files::SearchCriterion::Operator>(c.value("op", 0));
                        sc.value = c.value("value", String());
                        item.query.criteria.pushBack(std::move(sc));
                    }
                    item.query.sourcePath = req.sourcePath;
                    item.query.includeSubfolders = req.includeSubfolders;
                    item.query.matchMode = req.matchMode;
                }
                if (!item.id.isEmpty())
                {
                    items.pushBack(std::move(item));
                }
            }
        }
        catch (std::exception const& e)
        {
            MOSAIC_LOG_WARNING("CollectionsService", "Failed to load collections: {}", e.what());
        }
        catch (...)
        {
            MOSAIC_LOG_WARNING("CollectionsService", "Failed to load collections: unknown error");
        }
    }

    void CollectionsService::save() const
    {
        try
        {
            if (storageFilePath.isEmpty())
            {
                return;
            }

            Path path(storageFilePath);
            FileUtilities::createDirectories(path.parentPath());

            nlohmann::json j = nlohmann::json::array();

            for (auto const& item : items)
            {
                nlohmann::json obj;
                obj["id"] = item.id;
                obj["name"] = item.name;
                if (!item.icon.isEmpty())
                {
                    obj["icon"] = item.icon;
                }
                obj["type"] = (item.type == CollectionType::SmartCollection) ? "smart" : "collection";
                if (item.type == CollectionType::Collection)
                {
                    obj["files"] = item.paths;
                }
                else
                {
                    nlohmann::json q;
                    q["sourcePath"] = item.query.sourcePath;
                    q["includeSubfolders"] = item.query.includeSubfolders;
                    q["matchMode"] = (item.query.matchMode == Mosaic::Files::SearchMatchMode::All) ? 1 : 0;
                    nlohmann::json cc = nlohmann::json::array();

                    for (auto const& c : item.query.criteria)
                    {
                        cc.push_back({
                            {"field", static_cast<int>(c.field)},
                            {"type", static_cast<int>(c.type)},
                            {"op", static_cast<int>(c.op)},
                            {"value", c.value},
                        });
                    }
                    q["criteria"] = cc;
                    obj["query"] = q;
                }
                j.push_back(std::move(obj));
            }
            std::ofstream out(storageFilePath.stdString());
            if (out)
            {
                out << j.dump(2);
            }
        }
        catch (std::exception const& e)
        {
            MOSAIC_LOG_WARNING("CollectionsService", "Failed to save collections: {}", e.what());
        }
        catch (...)
        {
            MOSAIC_LOG_WARNING("CollectionsService", "Failed to save collections: unknown error");
        }
    }

    void CollectionsService::setSmartQuery(String const& id, Mosaic::Files::SearchRequest const& request)
    {
        for (auto& it : items)
        {
            if (it.id == id && it.type == CollectionType::SmartCollection)
            {
                it.query.sourcePath = request.sourcePath;
                it.query.includeSubfolders = request.includeSubfolders;
                it.query.matchMode = request.matchMode;
                it.query.criteria = request.criteria;
                it.query.fileSystem = nullptr;
                break;
            }
        }
    }

    bool CollectionsService::nameExists(String const& name) const
    {
        for (auto const& it : items)
        {
            if (it.name == name)
            {
                return true;
            }
        }
        return false;
    }

    void CollectionsService::addFilesToCollection(String const& id, Vector<String> const& paths)
    {
        for (auto& it : items)
        {
            if (it.id == id && it.type == CollectionType::Collection)
            {
                for (auto const& p : paths)
                {
                    if (std::find(it.paths.begin(), it.paths.end(), p) == it.paths.end())
                    {
                        it.paths.pushBack(p);
                    }
                }
                break;
            }
        }
    }
}
