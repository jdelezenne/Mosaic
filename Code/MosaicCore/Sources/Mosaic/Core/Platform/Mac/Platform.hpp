#pragma once

#ifdef __APPLE__

#include <CoreFoundation/CoreFoundation.h>
#include <CoreServices/CoreServices.h>
#include <sys/xattr.h>

#ifdef __OBJC__
#include <AppKit/AppKit.h>
#include <Foundation/Foundation.h>
#include <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#endif

#ifdef __MAC_OS_X_VERSION_MIN_REQUIRED
#if __MAC_OS_X_VERSION_MIN_REQUIRED >= 110000
#define MOSAIC_MACOS_11_AVAILABLE 1
#endif
#if __MAC_OS_X_VERSION_MIN_REQUIRED >= 120000
#define MOSAIC_MACOS_12_AVAILABLE 1
#endif
#endif

#ifdef __OBJC__
#define MOSAIC_AUTORELEASE_POOL() @autoreleasepool
#else
#define MOSAIC_AUTORELEASE_POOL() if (true)
#endif

#endif
