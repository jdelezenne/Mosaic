#pragma once

#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/TypeInfo/TypeInfo.hpp"
#include "Mosaic/Data/DataType.hpp"

namespace Mosaic::Data
{
    class Decoder;

    class DataHandle final
    {
    private:
        DataType type;
        SharedPtr<Decoder> decoder;

    public:
        DataHandle() = default;

        DataHandle(DataType type, SharedPtr<Decoder> decoder = nullptr)
            : type(type)
            , decoder(std::move(decoder))
        {
        }

        DataType const& getType() const
        {
            return type;
        }

        SharedPtr<Decoder> const& getDecoder() const
        {
            return decoder;
        }

        MOSAIC_TYPE_INFO(DataHandle)
        MOSAIC_FIELD(type)
    };
}
