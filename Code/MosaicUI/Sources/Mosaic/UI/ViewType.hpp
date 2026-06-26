#pragma once

namespace Mosaic::UI
{
    enum class ViewCategory
    {
        Tool, // Tool views are not associated with data and can be opened/closed/toggled
        Document, // Document views are associated with a DataKind and instantiated with DataSource
    };
}
