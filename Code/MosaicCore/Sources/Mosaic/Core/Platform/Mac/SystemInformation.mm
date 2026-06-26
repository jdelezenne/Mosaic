#include "Mosaic/Core/Platform/Mac/SystemInformation.hpp"

#include <sys/sysctl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <net/if_dl.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/socket.h>

#import <Foundation/Foundation.h>
#import <AppKit/AppKit.h>
#import <SystemConfiguration/SystemConfiguration.h>
#include <IOKit/IOKitLib.h>
#include <CoreFoundation/CoreFoundation.h>
#include "Mosaic/Core/LocaleUtilities.hpp"

#include <IOKit/IOKitLib.h>
#include <CoreFoundation/CoreFoundation.h>

namespace Mosaic
{
    namespace
    {
        String nsToStd(NSString* str)
        {
            if (str == nil)
            {
                return String();
            }

            return String([str UTF8String]);
        }
    }

    String getLocaleDisplayName(String const& localeTag, String const& uiLocaleTag)
    {
        @autoreleasepool
        {
            if (localeTag.isEmpty())
            {
                return String();
            }

            NSLocale* locale = nil;
            if (uiLocaleTag.isEmpty())
            {
                locale = [NSLocale currentLocale];
            }
            else
            {
                locale = [[[NSLocale alloc] initWithLocaleIdentifier:[NSString stringWithUTF8String:uiLocaleTag.asPointer()]] autorelease];
            }

            NSString* code = [NSString stringWithUTF8String:localeTag.asPointer()];
            NSString* name = [locale displayNameForKey:NSLocaleIdentifier value:code];
            if (name == nil)
            {
                return localeTag;
            }

            return String([name UTF8String]);
        }
    }

    CpuInfo MacSystemInformation::getCpuInfo() const
    {
        CpuInfo info;

        size_t size = 0;
        char brand[256] = {0};
        size = sizeof(brand);
        sysctlbyname("machdep.cpu.brand_string", &brand, &size, nullptr, 0);

        info.model = brand;
        int cores = 0;
        size = sizeof(cores);
        sysctlbyname("hw.physicalcpu_max", &cores, &size, nullptr, 0);

        info.coreCount = (uint32)cores;
        int threads = 0;
        size = sizeof(threads);
        sysctlbyname("hw.logicalcpu_max", &threads, &size, nullptr, 0);

        info.threadCount = (uint32)threads;
        uint64 freq = 0;
        size = sizeof(freq);
        sysctlbyname("hw.cpufrequency_max", &freq, &size, nullptr, 0);
        info.maxFrequencyGhz = (float)((double)freq / 1e9);

        return info;
    }

    MemoryInfo MacSystemInformation::getMemoryInfo() const
    {
        MemoryInfo m;

        int64 mem = 0;
        size_t size = sizeof(mem);
        sysctlbyname("hw.memsize", &mem, &size, nullptr, 0);
        m.totalBytes = (uint64)mem;

        // Approximate used via NSProcessInfo physicalMemory not providing used; leave zero for now
        return m;
    }

    Vector<GpuInfo> MacSystemInformation::getGpus() const
    {
        Vector<GpuInfo> out;
        io_iterator_t iter = IO_OBJECT_NULL;
        CFMutableDictionaryRef match = IOServiceMatching("IOPCIDevice");

        if (match && IOServiceGetMatchingServices(kIOMainPortDefault, match, &iter) == KERN_SUCCESS)
        {
            io_object_t obj;
            while ((obj = IOIteratorNext(iter)))
            {
                CFTypeRef classCode = IORegistryEntryCreateCFProperty(obj, CFSTR("class-code"), kCFAllocatorDefault, 0);
                uint32 cc = 0;

                if (classCode)
                {
                    if (CFGetTypeID(classCode) == CFDataGetTypeID() && CFDataGetLength((CFDataRef)classCode) >= 4)
                    {
                        const UInt8* b = CFDataGetBytePtr((CFDataRef)classCode);
                        cc = (uint32)b[0] | ((uint32)b[1] << 8) | ((uint32)b[2] << 16) | ((uint32)b[3] << 24);
                    }

                    CFRelease(classCode);
                }

                if ((cc >> 16) == 0x0003) // display controller
                {
                    GpuInfo g;
                    CFTypeRef model = IORegistryEntryCreateCFProperty(obj, CFSTR("model"), kCFAllocatorDefault, 0);

                    if (model && CFGetTypeID(model) == CFDataGetTypeID())
                    {
                        const UInt8* bytes = CFDataGetBytePtr((CFDataRef)model);
                        CFIndex len = CFDataGetLength((CFDataRef)model);
                        if (bytes && len > 0) g.model.replaceAll((const char*)bytes, (size_t)len);
                    }

                    if (model)
                    {
                        CFRelease(model);
                    }

                    CFTypeRef vend = IORegistryEntryCreateCFProperty(obj, CFSTR("vendor-id"), kCFAllocatorDefault, 0);

                    if (vend && CFGetTypeID(vend) == CFDataGetTypeID() && CFDataGetLength((CFDataRef)vend) >= 4)
                    {
                        const UInt8* b = CFDataGetBytePtr((CFDataRef)vend);
                        uint32 v = (uint32)b[0] | ((uint32)b[1] << 8) | ((uint32)b[2] << 16) | ((uint32)b[3] << 24);
                        char buf[16]; snprintf(buf, sizeof(buf), "0x%04x", v & 0xFFFF);
                        g.vendor = buf;
                    }

                    if (vend)
                    {
                        CFRelease(vend);
                    }

                    CFTypeRef vram = IORegistryEntryCreateCFProperty(obj, CFSTR("VRAM,totalsize"), kCFAllocatorDefault, 0);

                    if (vram && CFGetTypeID(vram) == CFDataGetTypeID() && CFDataGetLength((CFDataRef)vram) >= 4)
                    {
                        const UInt8* b = CFDataGetBytePtr((CFDataRef)vram);
                        uint32 s = (uint32)b[0] | ((uint32)b[1] << 8) | ((uint32)b[2] << 16) | ((uint32)b[3] << 24);
                        g.vramBytes = (uint64)s;
                    }

                    if (vram)
                    {
                        CFRelease(vram);
                    }

                    out.append(std::move(g));
                }

                IOObjectRelease(obj);
            }

            IOObjectRelease(iter);
        }

        // Apple Silicon GPUs (IOAccelerator family)
        {
            io_iterator_t iter2 = IO_OBJECT_NULL;
            CFMutableDictionaryRef match2 = IOServiceMatching("IOAccelerator");
            if (match2 && IOServiceGetMatchingServices(kIOMainPortDefault, match2, &iter2) == KERN_SUCCESS)
            {
                io_object_t obj;
                while ((obj = IOIteratorNext(iter2)))
                {
                    GpuInfo info;

                    // AGX accelerators often lack string 'model'; use IOName/IOClass as fallback and mark vendor Apple
                    CFTypeRef name = IORegistryEntryCreateCFProperty(obj, CFSTR("IOName"), kCFAllocatorDefault, 0);

                    if (name && CFGetTypeID(name) == CFStringGetTypeID())
                    {
                        char buf[256];
                        if (CFStringGetCString((CFStringRef)name, buf, sizeof(buf), kCFStringEncodingUTF8))
                        {
                            info.model = buf;
                        }
                    }

                    if (name)
                    {
                        CFRelease(name);
                    }

                    if (info.model.isEmpty())
                    {
                        CFTypeRef cls = IORegistryEntryCreateCFProperty(obj, CFSTR("IOClass"), kCFAllocatorDefault, 0);
                        if (cls && CFGetTypeID(cls) == CFStringGetTypeID())
                        {
                            char buf[256];

                            if (CFStringGetCString((CFStringRef)cls, buf, sizeof(buf), kCFStringEncodingUTF8))
                            {
                                info.model = buf;
                            }
                        }

                        if (cls)
                        {
                            CFRelease(cls);
                        }
                    }

                    info.vendor = "Apple";
                    out.append(std::move(info));
                    IOObjectRelease(obj);
                }

                IOObjectRelease(iter2);
            }
        }

        return out;
    }

    Vector<StorageInfo> MacSystemInformation::getStorageDevices() const
    {
        Vector<StorageInfo> out;
        NSArray<NSURL*>* volumes = [[NSFileManager defaultManager] mountedVolumeURLsIncludingResourceValuesForKeys:@[NSURLVolumeTotalCapacityKey, NSURLVolumeAvailableCapacityKey, NSURLVolumeNameKey] options:0];

        for (NSURL* url in volumes)
        {
            NSNumber* total = nil;
			[url getResourceValue:&total forKey:NSURLVolumeTotalCapacityKey error:nil];

            NSNumber* avail = nil;
			[url getResourceValue:&avail forKey:NSURLVolumeAvailableCapacityKey error:nil];

            StorageInfo info;
			info.totalBytes = total ? total.unsignedLongLongValue : 0;
			info.freeBytes = avail ? avail.unsignedLongLongValue : 0;
			info.filesystem = String();
			info.mountPoint = nsToStd([url path]);
			info.name = nsToStd([[NSFileManager defaultManager] displayNameAtPath:[url path]]);
            out.append(info);
        }
        return out;
    }

    OSInfo MacSystemInformation::getOSInfo() const
    {
        OSInfo os;

        NSProcessInfo* pi = [NSProcessInfo processInfo];
        os.name = "macOS";
        os.version = nsToStd([pi operatingSystemVersionString]);
        os.build = nsToStd([[NSDictionary dictionaryWithContentsOfFile:@"/System/Library/CoreServices/SystemVersion.plist"] objectForKey:@"ProductBuildVersion"]);

        return os;
    }

    MachineInfo MacSystemInformation::getMachineInfo() const
    {
        MachineInfo info;

        // Model Name is not directly available via sysctl; best-effort mapping via IOPlatformExpert
        // Fetch model identifier via sysctl
        char ident[256] = {0};
		size_t size = sizeof(ident);
        if (sysctlbyname("hw.model", &ident, &size, nullptr, 0) == 0)
        {
            info.modelIdentifier = ident;
        }

        // Try Marketing Model Number via SystemVersion dictionary (not always present)
        NSDictionary* hw = [NSDictionary dictionaryWithContentsOfFile:@"/System/Library/CoreServices/SystemVersion.plist"];
        NSString* prodName = [hw objectForKey:@"ProductName"];
        if (prodName)
		{
			info.modelName = nsToStd(prodName);
		}
        info.modelNumber = String();

        return info;
    }
}
