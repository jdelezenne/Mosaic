#pragma once

#include "Mosaic/Core/Types.hpp"

namespace Mosaic::DiskImage::Udif
{
	constexpr uint32 makeFourCc(char a, char b, char c, char d)
	{
		return (static_cast<uint32>(a) << 24) |
		       (static_cast<uint32>(b) << 16) |
		       (static_cast<uint32>(c) << 8)  |
		       (static_cast<uint32>(d));
	}

	enum class Tag : uint32
	{
		Koly = makeFourCc('k', 'o', 'l', 'y'),
		Blkx = makeFourCc('b', 'l', 'k', 'x'),
		Mish = makeFourCc('m', 'i', 's', 'h'),
	};

	enum class ChunkType : uint32
	{
		Raw   = makeFourCc('r', 'a', 'w', ' '),
		Zero  = makeFourCc('z', 'e', 'r', 'o'),
		Zlib  = makeFourCc('z', 'l', 'i', 'b'),
		Bzip  = makeFourCc('b', 'z', 'i', 'p'),
		Lzma  = makeFourCc('l', 'z', 'm', 'a'),
		Lzfse = makeFourCc('l', 'z', 'f', 's'),
	};
}
