#include "Mosaic/UI/Providers/FontViewProvider.hpp"
#include "Mosaic/Data/DataSource.hpp"
#include "Mosaic/UI/View.hpp"
#include "Mosaic/UI/ViewProvider.hpp"

namespace Mosaic
{
    Vector<ViewTypeInfo> FontViewProvider::getViews() const
    {
        ViewTypeInfo fontView;
        fontView.id = "document.font";
        fontView.title = "Font View";
        fontView.icon = "🔤";
        fontView.category = UI::ViewCategory::Document;
        fontView.isMultiInstance = true;
        fontView.isCloseable = true;
        fontView.description = "Font preview and information viewer";

        fontView.supportedTypeIds = {Data::DataTypeId::from<Mosaic::Font>()};
        fontView.supportedDataKinds = {
            Data::DataKind{Data::DataTypeId{"font"}, "ttf"},
            Data::DataKind{Data::DataTypeId{"font"}, "otf"},
            Data::DataKind{Data::DataTypeId{"font"}, "woff"},
            Data::DataKind{Data::DataTypeId{"font"}, "woff2"},
        };

        // Document view creation function that takes DataSource
        fontView.createDocumentView = [](std::shared_ptr<Data::DataSource> dataSource) -> std::unique_ptr<UI::View>
        {
            if (!dataSource || dataSource->getDataKind().getTypeId().getId() != MOSAIC_TYPE_ID(Mosaic::Font))
            {
                return nullptr;
            }

            // Create FontView with the data source
            return nullptr;
        };

        return {fontView};
    }

    ViewCapability FontViewProvider::getCapabilities() const
    {
        return ViewCapability::DocumentViews |
               ViewCapability::MultiInstance |
               ViewCapability::Dockable |
               ViewCapability::Floating |
               ViewCapability::Closeable;
    }
}
