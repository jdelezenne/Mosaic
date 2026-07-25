#pragma once

#include "Mosaic/Data/DataService.hpp"
#include "Mosaic/Data/Decoder.hpp"
#include "Mosaic/Data/Encoder.hpp"
#include "Mosaic/Providers/Provider.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

#include "Mosaic/Core/Foundation.hpp"

#include <utility>

namespace Mosaic
{
    class DataProvider final : public Provider
    {
        MOSAIC_TYPE_INFO(DataProvider)

    private:
        Vector<Data::DecoderInfo> decoders;
        Vector<Data::EncoderInfo> encoders;

    public:
        DataProvider(
            Vector<Data::DecoderInfo> decoders,
            Vector<Data::EncoderInfo> encoders = {})
            : decoders(std::move(decoders))
            , encoders(std::move(encoders))
        {
        }

        DataProvider(
            Data::DecoderInfo decoder)
            : decoders({std::move(decoder)})
        {
        }

        DataProvider(
            Data::EncoderInfo encoder)
            : encoders({std::move(encoder)})
        {
        }

        DataProvider(
            Data::DecoderInfo decoder,
            Data::EncoderInfo encoder)
            : decoders({std::move(decoder)})
            , encoders({std::move(encoder)})
        {
        }

        bool hasDecoderId(String const& id) const
        {
            for (auto const& info : decoders)
            {
                if (info.id == id)
                {
                    return true;
                }
            }

            return false;
        }

        Vector<Data::DecoderInfo> const& getDecoders() const
        {
            return decoders;
        }

        Vector<Data::EncoderInfo> const& getEncoders() const
        {
            return encoders;
        }

        void registerContributions() override
        {
            if (auto* ds = MOSAIC_SERVICE(Data::DataService))
            {
                for (auto const& info : decoders)
                {
                    ds->registerDecoder(info);
                }
                for (auto const& info : encoders)
                {
                    ds->registerEncoder(info);
                }
            }
        }

        void unregisterContributions() override
        {
            if (auto* ds = MOSAIC_SERVICE(Data::DataService))
            {
                for (auto const& info : decoders)
                {
                    ds->unregisterDecoder(info.id);
                }
                for (auto const& info : encoders)
                {
                    ds->unregisterEncoder(info.id);
                }
            }
        }
    };
}
