#pragma once

#include "Mosaic/Data/DataService.hpp"
#include "Mosaic/Data/DiskImageDecoder.hpp"
#include "Mosaic/UI/DocumentView.hpp"

namespace Mosaic
{
    class DiskImageView final : public UI::DocumentView
    {
    private:
        Vector<Data::DiskTrack> tracks;
        int selectedTrack = -1;

    public:
        DiskImageView();

        bool load() override;
        bool initialize() override;

    protected:
        void renderContent() override;
    };
}
