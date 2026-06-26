#include "ArchiveView.hpp"

#include "Mosaic/Data/DataService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/ViewService.hpp"

namespace Mosaic
{
    ArchiveView::ArchiveView()
        : DocumentView(UI::ViewLayoutFlags::None)
    {
    }


    bool ArchiveView::load()
    {
        auto& dataService = getService<Data::DataService>();

        auto decoderOption = dataService.getResourceDecoder(getResourceId());
        if (!decoderOption.hasValue())
        {
            return false;
        }

        Data::Decoder* decoder = decoderOption.getValue();
        if (decoder == nullptr)
        {
            return false;
        }

        TypeId const typeId = decoder->getTypeId();
        if (typeId != MOSAIC_TYPE_ID(Mosaic::Data::Archive))
        {
            return false;
        }

        return true;
    }

    bool ArchiveView::initialize()
    {
        return true;
    }

    void ArchiveView::renderContent()
    {
        ImGui::text("Archive");
        
        auto& dataService = getService<Data::DataService>();
        auto decoderOption = dataService.getResourceDecoder(getResourceId());
        if (!decoderOption.hasValue())
        {
            ImGui::text("No archive loaded");
            return;
        }

        ArchiveDecoder* decoder = dynamic_cast<ArchiveDecoder*>(decoderOption.getValue());
        if (decoder == nullptr)
        {
            ImGui::text("No archive decoder");
            return;
        }

        ImGui::text(getPath());

        ImGui::separator();

        if (listed.isEmpty())
        {
            auto const* ar = decoder->getArchive();
            listed = ar ? ar->entries : Vector<Data::ArchiveEntry>{};
        }

        ImGui::beginChild("entries", ImVec2(0, ImGui::GetTextLineHeightWithSpacing() * 20.0f), ImGui::ChildFlags::Borders);

        for (int i = 0; i < static_cast<int>(listed.getCount()); ++i)
        {
            auto const& e = listed[static_cast<size_t>(i)];
            bool sel = (selectedIndex == i);
            String label = e.isDirectory ? (String("[DIR] ") + e.path) : e.path;

            if (ImGui::selectable(label, sel))
            {
                selectedIndex = i;
            }

            if (ImGui::isItemHovered() && ImGui::isMouseDoubleClicked(ImGui::MouseButton::Left) && !e.isDirectory)
            {
                if (auto* viewService = MOSAIC_SERVICE(UI::ViewService))
                {
                    Data::ResourceLocation location;
                    location.kind = Data::ResourceKind::Archive;
                    Data::ArchiveLocation archiveEntry;
                    archiveEntry.baseResourceId = getResourceId();
                    archiveEntry.entryPath = e.path;
                    location.value = archiveEntry;
                    viewService->openResource(location);
                }
            }
        }

        ImGui::endChild();

        ImGui::separator();

        if (selectedIndex >= 0 && selectedIndex < static_cast<int>(listed.getCount()))
        {
            auto const& e = listed[static_cast<size_t>(selectedIndex)];
            ImGui::text(String("Entry: ") + e.path);
            ImGui::sameLine();
            if (!e.isDirectory)
            {
                if (ImGui::button("Open"))
                {
                    if (auto* viewService = MOSAIC_SERVICE(UI::ViewService))
                    {
                        Data::ResourceLocation location;
                        location.kind = Data::ResourceKind::Archive;
                        Data::ArchiveLocation archiveEntry;
                        archiveEntry.baseResourceId = getResourceId();
                        archiveEntry.entryPath = e.path;
                        location.value = archiveEntry;
                        viewService->openResource(location);
                    }
                }
            }
        }
    }
}
