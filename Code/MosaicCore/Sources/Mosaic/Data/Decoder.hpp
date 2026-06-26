#pragma once

#include "Mosaic/Core/Function.hpp"
#include "Mosaic/Core/Optional.hpp"
#include "Mosaic/Core/Result.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/TypeInfo/TypeInfo.hpp"
#include "Mosaic/Core/Vector.hpp"
#include "Mosaic/Data/DataErrors.hpp"
#include "Mosaic/Data/DataSource.hpp"
#include "Mosaic/Data/DataType.hpp"

namespace Mosaic::Data
{
    class Decoder;

    /// Alias for factory function creating a concrete Decoder
    using CreateDecoder = Function<SharedPtr<Decoder>()>;

    /// Alias for detector function used during selection without instantiating decoders
    using Detector = Function<Optional<DataType>(DataSource&)>;

    struct DecoderInfo final
    {
    public:
        String id;
        Vector<DataType> types;
        CreateDecoder create;
        Detector detector;

        MOSAIC_TYPE_INFO(DecoderInfo)
        MOSAIC_FIELD(id)
        MOSAIC_FIELD(types)
        MOSAIC_FIELD(create)
        MOSAIC_FIELD(detector)
    };

    class Decoder
    {
    protected:
        DataSource source;
        String decoderId;

    public:
        virtual ~Decoder() = default;

        virtual ErrorResult<DecoderError> initialize(DataSource source)
        {
            this->source = std::move(source);
            return makeSuccess<DecoderError>();
        }

        virtual void finalize()
        {
        }

        virtual ErrorResult<DecoderError> decode() = 0;

        virtual TypeId getTypeId() const
        {
            return TypeId::Invalid;
        }

        virtual void const* getData() const
        {
            return nullptr;
        }

        virtual void* getMutableData() const
        {
            return const_cast<void*>(getData());
        }

        String const& getDecoderId() const
        {
            return decoderId;
        }

        void setDecoderId(String const& id)
        {
            decoderId = id;
        }

        ResourceLocation const& getLocation() const
        {
            return source.location;
        }

    protected:
        DataSource& getSource()
        {
            return source;
        }
    };
}
