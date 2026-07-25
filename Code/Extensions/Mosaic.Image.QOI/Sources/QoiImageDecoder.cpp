#include "QoiImageDecoder.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"

#define QOI_IMPLEMENTATION
#include <qoi.h>

namespace Mosaic::Qoi
{
	ErrorResult<Data::DecoderError> QoiImageDecoder::decode()
	{
		if (image != nullptr)
		{
			return makeSuccess<Data::DecoderError>();
		}

		auto& source = getSource();
		if (source.stream == nullptr || !source.stream->canRead())
		{
			return Data::DecoderError::InvalidData;
		}

		int64 const length = source.stream->getLength();
		if (length <= 0)
		{
			return Data::DecoderError::InvalidData;
		}

		Vector<uint8> fileData;
		fileData.resize(static_cast<usize>(length));
		usize const bytesRead = source.stream->read(fileData.asMutablePointer(), fileData.getCount());

		if (bytesRead != fileData.getCount())
		{
			return Data::DecoderError::IoError;
		}

		qoi_desc desc;
		void* pixels = qoi_decode(fileData.asPointer(), static_cast<int>(fileData.getCount()), &desc, 0);

		if (pixels == nullptr)
		{
			return Data::DecoderError::InvalidData;
		}

		Data::PixelFormat format = Data::PixelFormat::Unknown;
		if (desc.channels == 3)
		{
			format = Data::PixelFormat::RGB8;
		}
		else if (desc.channels == 4)
		{
			format = Data::PixelFormat::RGBA8;
		}
		else
		{
			QOI_FREE(pixels);
			return Data::DecoderError::UnsupportedFormat;
		}

		usize const imageDataSize = static_cast<usize>(desc.width) * static_cast<usize>(desc.height) * static_cast<usize>(desc.channels);
		imageBuffer.resize(imageDataSize);
		std::memcpy(imageBuffer.asMutablePointer(), pixels, imageDataSize);

		QOI_FREE(pixels);

		image = Mosaic::makeUnique<Data::Image>();

		Data::ImageFrame imageFrame;
		imageFrame.image.width = static_cast<int>(desc.width);
		imageFrame.image.height = static_cast<int>(desc.height);
		imageFrame.image.channels = static_cast<int>(desc.channels);
		imageFrame.image.bitDepth = 8;
		imageFrame.image.format = format;
		imageFrame.image.stride = static_cast<int>(desc.width * desc.channels);
		imageFrame.image.colorSpace = (desc.colorspace == QOI_SRGB) ? Data::ColorSpace::sRGB : Data::ColorSpace::Unknown;

		image->frames.append(imageFrame);

		return makeSuccess<Data::DecoderError>();
	}

	Result<Data::FrameBuffer, Data::DecoderError> QoiImageDecoder::getFrameBuffer(int frameIndex) const
	{
		if (frameIndex != 0)
		{
			return Data::DecoderError::InvalidData;
		}

		if (image == nullptr || imageBuffer.isEmpty())
		{
			return Data::DecoderError::InvalidData;
		}

		Data::FrameBuffer frameBuffer;
		frameBuffer.data = imageBuffer.asPointer();
		frameBuffer.width = image->frames[0].image.width;
		frameBuffer.height = image->frames[0].image.height;
		frameBuffer.stride = image->frames[0].image.stride;
		frameBuffer.format = image->frames[0].image.format;

		return frameBuffer;
	}
}

