#pragma once

#include "Mosaic/Core/Function.hpp"
#include "Mosaic/Core/HashMap.hpp"
#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Core/TypeInfo/TypeInfo.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Data/DataErrors.hpp"
#include "Mosaic/Data/DataType.hpp"
#include "Mosaic/Data/EncodingOptions.hpp"
#include "Mosaic/Data/FileExtension.hpp"
#include "Mosaic/Storage/Stream.hpp"

namespace Mosaic::Data
{
    class Decoder;
    class Encoder;

    using CreateEncoder = Function<UniquePtr<Encoder>()>;

    struct EncoderInfo final
    {
        String id;
        Vector<DataType> types; // (typeId, extension[, mime]) pairs
        CreateEncoder create;

        MOSAIC_TYPE_INFO(EncoderInfo)
        MOSAIC_FIELD(id)
        MOSAIC_FIELD(types)
        MOSAIC_FIELD(create)
    };

    struct EncodingContext final
    {
        DataType type;
        Decoder* decoder = nullptr;

        Stream* stream = nullptr;
        FileExtension extension;
        HashMap<String, EncodingOptionValue> options;
    };

    class Encoder
    {
    private:
        EncodingContext currentContext{};

    public:
        virtual ~Encoder() = default;

        virtual ErrorResult<EncoderError> initialize([[maybe_unused]] EncodingContext const& context)
        {
            if (context.decoder == nullptr)
            {
                return Data::EncoderError::InvalidInput;
            }

            currentContext = context;
            return makeSuccess<EncoderError>();
        }

        virtual void finalize()
        {
            currentContext = {};
        }

        virtual ErrorResult<EncoderError> encode()
        {
            return EncoderError::NotSupported;
        }

    protected:
        EncodingContext const& getEncodingContext() const
        {
            return currentContext;
        }
    };
}
