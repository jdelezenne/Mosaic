#pragma once

#include "FlicFormat.hpp"

#include "Mosaic/Data/Encoder.hpp"

namespace Mosaic::Flic
{
    class FlicImageEncoder final : public Data::Encoder
    {
    public:
        ErrorResult<Data::EncoderError> encode() override;

    private:
        int width = 0;
        int height = 0;
        int frameCount = 0;
        int offsetFrame1 = 0;
        int offsetFrame2 = 0;
        Colormap prevColormap;
        Vector<uint8> prevFrameData;

        void writeColorChunk(Stream& stream, Colormap const& colormap);
        void writeBrunChunk(Stream& stream, uint8 const* pixels);
        void writeBrunLineChunk(Stream& stream, uint8 const* pixels, int y);
        void writeLcChunk(Stream& stream, uint8 const* pixels);
        void writeLcLineChunk(Stream& stream, uint8 const* pixels, int y);
    };
}
