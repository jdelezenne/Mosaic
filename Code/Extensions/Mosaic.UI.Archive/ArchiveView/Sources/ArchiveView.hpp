#pragma once

#include "Mosaic/Data/ArchiveDecoder.hpp"
#include "Mosaic/Data/DataService.hpp"
#include "Mosaic/UI/DocumentView.hpp"

#include "Mosaic/Core/Pointers.hpp"

namespace Mosaic
{
    class ArchiveView final : public UI::DocumentView
    {
    private:
        int selectedIndex = -1;
        Vector<Data::ArchiveEntry> listed;

    public:
        ArchiveView();

        bool load() override;
        bool initialize() override;

    protected:
        void renderContent() override;
    };
}
