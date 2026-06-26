#pragma once

#include "FlicFormat.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Data/ImageDecoder.hpp"

namespace Mosaic::Flic
{
    class FlicImageDecoder final : public ImageDecoder
    {
    private:
        UniquePtr<Data::Image> image;
        Vector<Vector<uint8>> frameBuffers;
        Vector<Colormap> colormaps;
        int width = 0;
        int height = 0;
        int frameCount = 0;
        int offsetFrame1 = 0;
        int offsetFrame2 = 0;

    public:
        Data::Image const* getImage() const override
        {
            return image.get();
        }

        ErrorResult<Data::DecoderError> decode() override;
        Result<Data::FrameBuffer, Data::DecoderError> getFrameBuffer(int frameIndex) const override;

    private:
        bool readHeader(Stream& stream, Header& header);
        bool readFrame(Stream& stream, int frameIndex, uint8* pixels, Colormap& colormap);
        void readChunk(Stream& stream, uint8* pixels, Colormap& colormap);
        void readBlackChunk(uint8* pixels);
        void readCopyChunk(Stream& stream, uint8* pixels);
        void readColorChunk(Stream& stream, Colormap& colormap, bool oldColorChunk);
        void readBrunChunk(Stream& stream, uint8* pixels);
        void readLcChunk(Stream& stream, uint8* pixels);
        void readDeltaChunk(Stream& stream, uint8* pixels);
    };
}
