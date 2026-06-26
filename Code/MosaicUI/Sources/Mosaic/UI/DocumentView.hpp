#pragma once

#include "Mosaic/Data/DataService.hpp"
#include "Mosaic/UI/ToolView.hpp"

#include <optional>

namespace Mosaic::UI
{
    class DocumentView : public ToolView
    {
    private:
        String path;
        Data::DataService::ResourceId resourceId = 0;

    protected:
        DocumentView(ViewLayoutFlags flags = ViewLayoutFlags::None)
            : ToolView(flags)
        {
        }

    public:
        virtual bool load()
        {
            return false;
        }

        virtual bool canSave() const
        {
            return false;
        }

        virtual bool save(Optional<String> const& /*targetPath*/ = std::nullopt)
        {
            return false;
        }

        String getPath() const
        {
            return path;
        }

        void setPath(String value)
        {
            path = std::move(value);
        }

        Data::DataService::ResourceId getResourceId() const
        {
            return resourceId;
        }

        void setResourceId(Data::DataService::ResourceId id)
        {
            resourceId = id;
        }
    };
}
