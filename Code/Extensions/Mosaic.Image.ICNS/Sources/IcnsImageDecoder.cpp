#include "IcnsImageDecoder.hpp"
#include "IcnsFormat.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Ark/Collections/ByteOrder.hpp"
#include "Mosaic/Data/DataService.hpp"
#include "Mosaic/Data/ImageDecoder.hpp"
#include "Mosaic/Graphics/ImageConversions.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Storage/MemoryStream.hpp"
#include "Mosaic/Storage/Stream.hpp"

namespace Mosaic::Icns
{
    namespace
    {
        inline bool isIcns(uint8 const* p, usize n)
        {
            Ark::Collections::Slice<uint8 const> const bytes(p, n);
            return (n >= 8 && Ark::ByteSwap::loadUInt32BE(bytes.subslice(0)) == Icns::icnsSignature);
        }

        struct SubImage
        {
            int width = 0;
            int height = 0;
            Vector<uint8> rgba;
        };

        inline bool isPngSig(uint8 const* p, usize n)
        {
            return (n >= 8 && p[0] == 0x89 && p[1] == 'P' && p[2] == 'N' && p[3] == 'G' && p[4] == 0x0D && p[5] == 0x0A && p[6] == 0x1A && p[7] == 0x0A);
        }

        Optional<std::pair<int, int>> sizeForType(uint32 t)
        {
            switch (t)
            {
                case static_cast<uint32>(Icns::ElementType::Icp4):
                    return std::make_pair(16, 16);
                case static_cast<uint32>(Icns::ElementType::Icp5):
                    return std::make_pair(32, 32);
                case static_cast<uint32>(Icns::ElementType::Icp6):
                    return std::make_pair(48, 48);
                case static_cast<uint32>(Icns::ElementType::Ic07):
                    return std::make_pair(128, 128);
                case static_cast<uint32>(Icns::ElementType::Ic08):
                    return std::make_pair(256, 256);
                case static_cast<uint32>(Icns::ElementType::Ic09):
                    return std::make_pair(512, 512);
                case static_cast<uint32>(Icns::ElementType::Ic10):
                    return std::make_pair(1024, 1024);
                case static_cast<uint32>(Icns::ElementType::Ic11):
                    return std::make_pair(32, 32);
                case static_cast<uint32>(Icns::ElementType::Ic12):
                    return std::make_pair(64, 64);
                case static_cast<uint32>(Icns::ElementType::Ic13):
                    return std::make_pair(256, 256);
                case static_cast<uint32>(Icns::ElementType::Ic14):
                    return std::make_pair(512, 512);
                case static_cast<uint32>(Icns::ElementType::Ic04):
                    return std::make_pair(16, 16);
                case static_cast<uint32>(Icns::ElementType::Ic05):
                    return std::make_pair(32, 32);
                case static_cast<uint32>(Icns::ElementType::Is32):
                    return std::make_pair(16, 16);
                case static_cast<uint32>(Icns::ElementType::Il32):
                    return std::make_pair(32, 32);
                case static_cast<uint32>(Icns::ElementType::Ih32):
                    return std::make_pair(48, 48);
                case static_cast<uint32>(Icns::ElementType::It32):
                    return std::make_pair(128, 128);
                case static_cast<uint32>(Icns::ElementType::Icsb):
                    return std::make_pair(18, 18);
                default:
                    return nilOption;
            }
        }
    }

    ErrorResult<Data::DecoderError> IcnsImageDecoder::decode()
    {
        auto& source = getSource();

        int64 const length = source.stream->getLength();
        if (length <= 0)
        {
            return Data::DecoderError::InvalidData;
        }

        Vector<uint8> file;
        file.resize(static_cast<usize>(length));
        usize const got = source.stream->read(file.asMutablePointer(), file.getCount());
        if (got != file.getCount())
        {
            return Data::DecoderError::InvalidData;
        }

        if (!isIcns(file.asPointer(), file.getCount()))
        {
            return Data::DecoderError::InvalidData;
        }

        Ark::Collections::Slice<uint8 const> const fileBytes(file.asPointer(), file.getCount());

        uint32 const totalLen = Ark::ByteSwap::loadUInt32BE(fileBytes.subslice(4));
        if (totalLen > file.getCount())
        {
            // allow truncated size fields but cap to file size
        }

        Vector<SubImage> images;
        usize pos = 8;
        while (pos + 8 <= file.getCount())
        {
            uint32 type = Ark::ByteSwap::loadUInt32BE(fileBytes.subslice(pos + 0));
            uint32 length = Ark::ByteSwap::loadUInt32BE(fileBytes.subslice(pos + 4));
            if (length < 8)
            {
                break;
            }

            usize payloadOffset = pos + 8;
            usize payloadSize = std::min<usize>(static_cast<usize>(length) - 8u, file.getCount() - payloadOffset);
            uint8 const* payload = file.asPointer() + payloadOffset;

            auto wh = sizeForType(type);

            [[maybe_unused]] bool handled = false;

            if (payloadSize >= 8 && isPngSig(payload, payloadSize))
            {
                Data::DataSource memorySource;
                memorySource.stream = Mosaic::makeShared<MemoryStream>(Vector<uint8>(payload, payload + payloadSize));

                auto& dataService = getService<Data::DataService>();

                auto pngDecoderPtr = dataService.createDecoder(
                    memorySource,
                    Data::FileExtension("png"),
                    Mosaic::getTypeId<Data::Image>());

                auto pngDecoder = dynamic_cast<ImageDecoder*>(pngDecoderPtr.get());

                if (pngDecoder != nullptr)
                {
                    auto initResult = pngDecoder->initialize(memorySource);
                    if (initResult.isError())
                    {
                        return Data::DecoderError::NotSupported;
                    }

                    auto decodeResult = pngDecoder->decode();
                    if (decodeResult.isError())
                    {
                        return Data::DecoderError::NotSupported;
                    }

                    auto* decodedImage = static_cast<Data::Image const*>(pngDecoder->getData());
                    if (decodedImage != nullptr && !decodedImage->frames.isEmpty())
                    {
                        Data::ImageBuffer const& imageBuffer = decodedImage->frames.front().image;

                        SubImage subImage;
                        subImage.width = imageBuffer.width;
                        subImage.height = imageBuffer.height;

                        auto frameBufferResult = pngDecoder->getFrameBuffer(0);
                        if (frameBufferResult.isError())
                        {
                            return Data::DecoderError::NotSupported;
                        }

                        auto pixels = frameBufferResult.getValue().data;

                        if (imageBuffer.format == Data::PixelFormat::RGBA8)
                        {
                            subImage.rgba = Vector<uint8>(pixels, pixels + static_cast<usize>(imageBuffer.width) * static_cast<usize>(imageBuffer.height) * 4u);
                        }
                        else if (imageBuffer.format == Data::PixelFormat::RGB8)
                        {
                            subImage.rgba.resize(static_cast<usize>(imageBuffer.width) * static_cast<usize>(imageBuffer.height) * 4u);
                            for (int i = 0; i < imageBuffer.width * imageBuffer.height; ++i)
                            {
                                subImage.rgba[static_cast<usize>(i) * 4u + 0] = pixels[static_cast<usize>(i) * 3u + 0];
                                subImage.rgba[static_cast<usize>(i) * 4u + 1] = pixels[static_cast<usize>(i) * 3u + 1];
                                subImage.rgba[static_cast<usize>(i) * 4u + 2] = pixels[static_cast<usize>(i) * 3u + 2];
                                subImage.rgba[static_cast<usize>(i) * 4u + 3] = 255;
                            }
                        }

                        if (!subImage.rgba.isEmpty())
                        {
                            images.append(std::move(subImage));
                            handled = true;
                        }
                    }
                }
            }
            else if (
                type == static_cast<uint32>(Icns::ElementType::Ic04) ||
                type == static_cast<uint32>(Icns::ElementType::Ic05) ||
                type == static_cast<uint32>(Icns::ElementType::Is32) ||
                type == static_cast<uint32>(Icns::ElementType::Il32) ||
                type == static_cast<uint32>(Icns::ElementType::Ih32) ||
                type == static_cast<uint32>(Icns::ElementType::It32) ||
                type == static_cast<uint32>(Icns::ElementType::Icsb))
            {
                if (wh.hasValue())
                {
                    int const w = wh->first;
                    int const h = wh->second;
                    usize const need = static_cast<usize>(w) * static_cast<usize>(h) * 4u;

                    if (payloadSize >= need)
                    {
                        SubImage si;
                        si.width = w;
                        si.height = h;
                        si.rgba.resize(need);
                        Graphics::ImageConversions::convertArgbToRgba(payload, si.rgba.asMutablePointer(), w * h);
                        images.append(std::move(si));
                        handled = true;
                    }
                }
            }

            pos += static_cast<usize>(length);
            if (length == 0)
            {
                break;
            }
        }

        if (images.isEmpty())
        {
            return Data::DecoderError::InvalidData;
        }

        usize bestIndex = 0;
        usize bestArea = 0;
        for (usize i = 0; i < images.getCount(); ++i)
        {
            usize area = static_cast<usize>(std::max(0, images[i].width)) * static_cast<usize>(std::max(0, images[i].height));
            if (area > bestArea)
            {
                bestArea = area;
                bestIndex = i;
            }
        }

        auto result = std::make_unique<Data::Image>();
        Data::ImageFrame frame;
        frame.image.width = images[bestIndex].width;
        frame.image.height = images[bestIndex].height;
        frame.image.channels = 4;
        frame.image.bitDepth = 8;
        frame.image.format = Data::PixelFormat::RGBA8;
        frame.image.stride = frame.image.width * 4;

        result->frames.append(std::move(frame));
        image.reset(result.release());

        imagePixels.append(images[bestIndex].rgba);

        return makeSuccess<Data::DecoderError>();
    }

    Result<Data::FrameBuffer, Data::DecoderError> IcnsImageDecoder::getFrameBuffer(int frameIndex) const
    {
        if (image == nullptr)
        {
            return Data::DecoderError::InvalidData;
        }

        if (frameIndex < 0 || static_cast<usize>(frameIndex) >= image->frames.getCount())
        {
            return Data::DecoderError::InvalidData;
        }

        auto const& imageBuffer = image->frames[static_cast<usize>(frameIndex)].image;

        Data::FrameBuffer frameBuffer;
        frameBuffer.width = imageBuffer.width;
        frameBuffer.height = imageBuffer.height;
        frameBuffer.stride = imageBuffer.stride;
        frameBuffer.format = imageBuffer.format;
        frameBuffer.data = imagePixels[frameIndex].asPointer();

        return frameBuffer;
    }
}
