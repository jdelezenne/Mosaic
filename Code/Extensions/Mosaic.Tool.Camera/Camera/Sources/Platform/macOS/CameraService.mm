#include "CameraService.hpp"

#include "Mosaic/Core/Foundation.hpp"
#include "Platform/macOS/CameraService.hpp"

#import <AVFoundation/AVFoundation.h>
#import <CoreMedia/CoreMedia.h>
#import <CoreVideo/CoreVideo.h>

@interface MosaicCameraDelegate : NSObject<AVCaptureVideoDataOutputSampleBufferDelegate>
@property(nonatomic, assign) Mosaic::MacCameraService* service;
@end

@implementation MosaicCameraDelegate

- (void)captureOutput:(AVCaptureOutput*)output didOutputSampleBuffer:(CMSampleBufferRef)sampleBuffer fromConnection:(AVCaptureConnection*)connection
{
	(void)output;
	(void)connection;
	CVImageBufferRef imageBuffer = CMSampleBufferGetImageBuffer(sampleBuffer);
	if (imageBuffer == nullptr || self.service == nullptr)
	{
		return;
	}

	CVPixelBufferLockBaseAddress(imageBuffer, kCVPixelBufferLock_ReadOnly);
	void const* base = CVPixelBufferGetBaseAddress(imageBuffer);
	size_t width = CVPixelBufferGetWidth(imageBuffer);
	size_t height = CVPixelBufferGetHeight(imageBuffer);
	size_t bytesPerRow = CVPixelBufferGetBytesPerRow(imageBuffer);

	if (base != nullptr && width > 0 && height > 0)
	{
		size_t const expectedBytes = width * height * 4;
		Ark::Collections::Array<uint8> rgba;
		rgba.resize(expectedBytes);

		// Convert BGRA -> RGBA line by line
		uint8 const* src = static_cast<uint8 const*>(base);
		for (size_t y = 0; y < height; ++y)
		{
			uint8 const* row = src + y * bytesPerRow;
			for (size_t x = 0; x < width; ++x)
			{
				uint8 b = row[x * 4 + 0];
				uint8 g = row[x * 4 + 1];
				uint8 r = row[x * 4 + 2];
				uint8 a = row[x * 4 + 3];
				size_t idx = (y * width + x) * 4;
				rgba[idx + 0] = r;
				rgba[idx + 1] = g;
				rgba[idx + 2] = b;
				rgba[idx + 3] = a;
			}
		}

		self.service->onVideoFrame(rgba, static_cast<int>(width), static_cast<int>(height));
	}

	CVPixelBufferUnlockBaseAddress(imageBuffer, kCVPixelBufferLock_ReadOnly);
}
@end

namespace Mosaic
{
	class MacCameraServiceImpl
	{
	public:
		AVCaptureSession* session = nil;
		AVCaptureDeviceInput* deviceInput = nil;
		AVCaptureVideoDataOutput* videoOutput = nil;
		dispatch_queue_t videoQueue = nil;
		MosaicCameraDelegate* delegate = nil;

		Vector<uint8> lastFrame;
		int lastWidth = 0;
		int lastHeight = 0;

		~MacCameraServiceImpl()
		{
			videoQueue = nil;
		}
	};

	MacCameraService::~MacCameraService() = default;

	bool MacCameraService::start(CameraFrameCallback onFrame)
	{
		if (running)
		{
			return true;
		}

		callback = std::move(onFrame);

		impl = new MacCameraServiceImpl();

		impl->session = [[AVCaptureSession alloc] init];
		impl->session.sessionPreset = AVCaptureSessionPresetHigh;

		AVCaptureDevice* device = [AVCaptureDevice defaultDeviceWithMediaType:AVMediaTypeVideo];
		if (!device)
		{
			delete impl; impl = nullptr;
			return false;
		}

		NSError* error = nil;
		impl->deviceInput = [AVCaptureDeviceInput deviceInputWithDevice:device error:&error];
		if (error || ![impl->session canAddInput:impl->deviceInput])
		{
			delete impl; impl = nullptr;
			return false;
		}
		[impl->session addInput:impl->deviceInput];

		impl->videoOutput = [[AVCaptureVideoDataOutput alloc] init];
		impl->videoOutput.videoSettings = @{ (id)kCVPixelBufferPixelFormatTypeKey : @(kCVPixelFormatType_32BGRA) };
		impl->videoOutput.alwaysDiscardsLateVideoFrames = YES;

		impl->videoQueue = dispatch_queue_create("mosaic.camera.queue", DISPATCH_QUEUE_SERIAL);
		impl->delegate = [[MosaicCameraDelegate alloc] init];
		impl->delegate.service = this;
		[impl->videoOutput setSampleBufferDelegate:impl->delegate queue:impl->videoQueue];

		if (![impl->session canAddOutput:impl->videoOutput])
		{
			delete impl; impl = nullptr;
			return false;
		}
		[impl->session addOutput:impl->videoOutput];

		[impl->session startRunning];
		running = true;
		return true;
	}

	void MacCameraService::stop()
	{
		if (!running)
		{
			return;
		}
		if (impl && impl->session)
		{
			[impl->session stopRunning];
		}
		delete impl; impl = nullptr;
		running = false;
	}

	bool MacCameraService::isRunning() const
	{
		return running;
	}

	bool MacCameraService::capturePhoto(Vector<uint8>& outRgba, int& outWidth, int& outHeight)
	{
		if (!impl)
		{
			return false;
		}
		if (impl->lastFrame.isEmpty() || impl->lastWidth <= 0 || impl->lastHeight <= 0)
		{
			return false;
		}
		outRgba = impl->lastFrame;
		outWidth = impl->lastWidth;
		outHeight = impl->lastHeight;
		return true;
	}

	void MacCameraService::onVideoFrame(Vector<uint8> const& rgba, int width, int height)
	{
		if (!impl)
		{
			return;
		}
		impl->lastFrame = rgba;
		impl->lastWidth = width;
		impl->lastHeight = height;
        if (callback)
        {
            callback(rgba.asPointer(), width, height);
        }
	}
}
