#pragma once

#include "Mosaic/Builtins/Data/Archive.hpp"
#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"
#include "Mosaic/Data/Decoder.hpp"
#include "Mosaic/Storage/Stream.hpp"

namespace Mosaic
{
    class ArchiveDecoder : public Data::Decoder
    {
    public:
        virtual ~ArchiveDecoder() = default;

        TypeId getTypeId() const override
        {
            return Mosaic::getTypeId<Data::Archive>();
        }

        void const* getData() const override
        {
            return getArchive();
        }

        virtual Data::Archive const* getArchive() const = 0;

        virtual Data::DataSource getEntry(String const& entryPath) const = 0;
    };
}
