#pragma once

#include "Mosaic/Builtins/Data/Text.hpp"
#include "Mosaic/Builtins/Decoders/TextDecoder.hpp"
#include "Mosaic/Data/Encoder.hpp"

namespace Mosaic
{
    class TextEncoder final : public Data::Encoder
    {
    public:
        ErrorResult<Data::EncoderError> encode() override
        {
            auto const& context = getEncodingContext();

            if (context.decoder == nullptr)
            {
                return Data::EncoderError::InvalidInput;
            }

            auto const* textDecoder = dynamic_cast<TextDecoder const*>(context.decoder);
            if (textDecoder == nullptr)
            {
                return Data::EncoderError::NotSupported;
            }

            StringView content = textDecoder->getContent();
            context.stream->write(content.asPointer(), content.getCount());
            return {};
        }
    };
}
