#include "DiskImageView.hpp"
#include "IsoArchiveDecoder.hpp"

#include "Mosaic/Builtins/Data/DiskImage.hpp"
#include "Mosaic/Data/DataService.hpp"
#include "Mosaic/Data/DataSource.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/ViewService.hpp"

namespace Mosaic
{
    DiskImageView::DiskImageView()
        : DocumentView(UI::ViewLayoutFlags::None)
    {
    }


    bool DiskImageView::load()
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
        if (typeId != MOSAIC_TYPE_ID(Mosaic::Data::DiskImage))
        {
            return false;
        }

        DiskImageDecoder* diskDecoder = dynamic_cast<DiskImageDecoder*>(decoder);
        if (diskDecoder == nullptr)
        {
            return false;
        }

        tracks = diskDecoder->getTracks();
        return true;
    }

    bool DiskImageView::initialize()
    {
        return true;
    }

    void DiskImageView::renderContent()
    {
        ImGui::text("Disk Image");
        
        auto& dataService = getService<Data::DataService>();
        auto decoderOption = dataService.getResourceDecoder(getResourceId());
        if (!decoderOption.hasValue())
        {
            ImGui::text("No disk image loaded");
            return;
        }

        DiskImageDecoder* decoder = dynamic_cast<DiskImageDecoder*>(decoderOption.getValue());
        if (decoder == nullptr)
        {
            ImGui::text("No disk image decoder");
            return;
        }

        ImGui::separator();
        ImGui::textFormat("Tracks: {}", tracks.getCount());
        ImGui::beginChild("tracks", ImVec2(0, ImGui::GetTextLineHeightWithSpacing() * 12.0f), ImGui::ChildFlags::Borders);
        for (int i = 0; i < static_cast<int>(tracks.getCount()); ++i)
        {
            auto const& track = tracks[static_cast<size_t>(i)];
            bool sel = (selectedTrack == i);
            String label = "Track " + StringUtilities::toString(track.number) + " - " + (track.type == Data::DiskTrackType::Data ? "Data" : "Audio") +
                           " - " + StringUtilities::toString(track.sectorSize) + "B x " + StringUtilities::toString(track.sectorCount);
            if (ImGui::selectable(label, sel))
            {
                selectedTrack = i;
            }
        }
        ImGui::endChild();

        ImGui::separator();

        if (selectedTrack >= 0 && selectedTrack < static_cast<int>(tracks.getCount()))
        {
            auto const& track = tracks[static_cast<size_t>(selectedTrack)];

            ImGui::textFormat("Selected: #{}", track.number);

            if (track.type == Data::DiskTrackType::Data)
            {
                if (ImGui::button("Open"))
                {
                    auto base = decoder->createTrackStream(track.number);

                    if (base != nullptr)
                    {
                        Data::DataSource source;
                        source.stream = base;

                        Mosaic::IsoArchiveDecoder iso;
                        iso.initialize(source);
                        iso.decode();
                        auto entries = iso.getEntries();
                        iso.close();
                        if (!entries.isEmpty())
                        {
                            if (auto* viewService = MOSAIC_SERVICE(UI::ViewService))
                            {
                                Data::ResourceLocation location;
                                location.kind = Data::ResourceKind::Disk;
                                Data::DiskLocation diskLocation;
                                diskLocation.partitionIndex = track.number;
                                location.value = diskLocation;
                                viewService->openResource(location, nilOption, String("decoder.archive.iso"));
                            }
                            return;
                        }
                    }
                }
            }
        }
    }
}
