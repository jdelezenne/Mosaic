#include "ImageWrite.hpp"

#import <AppKit/AppKit.h>

namespace Mosaic
{
	static NSBitmapImageFileType inferTypeFromPath(String const& filePath)
	{
		NSString* path = [NSString stringWithUTF8String:filePath.asPointer()];
		NSString* ext = [[path pathExtension] lowercaseString];
		if ([ext isEqualToString:@"jpg"] || [ext isEqualToString:@"jpeg"]) return NSBitmapImageFileTypeJPEG;
		if ([ext isEqualToString:@"bmp"]) return NSBitmapImageFileTypeBMP;
		if ([ext isEqualToString:@"tiff"] || [ext isEqualToString:@"tif"]) return NSBitmapImageFileTypeTIFF;
		if ([ext isEqualToString:@"gif"]) return NSBitmapImageFileTypeGIF;
		return NSBitmapImageFileTypePNG;
	}

	bool saveRgbaPng(String const& filePath, uint8_t const* rgbaPixels, int width, int height)
	{
		if (!rgbaPixels || width <= 0 || height <= 0)
		{
			return false;
		}

		NSBitmapImageRep* rep = [[NSBitmapImageRep alloc]
			initWithBitmapDataPlanes:NULL
			pixelsWide:width
			pixelsHigh:height
			bitsPerSample:8
			samplesPerPixel:4
			hasAlpha:YES
			isPlanar:NO
			colorSpaceName:NSCalibratedRGBColorSpace
			bytesPerRow:width * 4
			bitsPerPixel:32];
		if (!rep)
		{
			return false;
		}

		unsigned char* dest = [rep bitmapData];
		if (!dest)
		{
			return false;
		}

		// RGBA -> RGBA copy preserving row order
		for (int y = 0; y < height; ++y)
		{
			unsigned char const* srcRow = rgbaPixels + y * width * 4;
			unsigned char* dstRow = dest + y * width * 4;
			memcpy(dstRow, srcRow, static_cast<size_t>(width) * 4);
		}

		NSDictionary* props = @{};
		NSBitmapImageFileType type = inferTypeFromPath(filePath);
		NSData* data = [rep representationUsingType:type properties:props];
		if (!data)
		{
			return false;
		}

		NSString* path = [NSString stringWithUTF8String:filePath.asPointer()];
		BOOL ok = [data writeToFile:path atomically:YES];
		return ok == YES;
	}
}


