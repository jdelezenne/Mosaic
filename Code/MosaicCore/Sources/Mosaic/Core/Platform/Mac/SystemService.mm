#ifdef __APPLE__

#include "Mosaic/Core/Platform/Mac/SystemService.hpp"
#include "Mosaic/Core/StringUtilities.hpp"

#include <climits>
#include <filesystem>

#import <Cocoa/Cocoa.h>
#if __has_include(<UniformTypeIdentifiers/UniformTypeIdentifiers.h>)
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#endif
#import <ApplicationServices/ApplicationServices.h>
#import <objc/runtime.h>
#include <sys/utsname.h>
#include <pwd.h>
#include <mach-o/dyld.h>

static char kMosaicOpenPanelFilterHandlerKey;

@interface MosaicOpenPanelFilterHandler : NSObject
@property(nonatomic, assign) NSOpenPanel* panel;
@property(nonatomic, strong) NSArray* optionContentTypes; // NSArray<NSArray<UTType*>*>
@property(nonatomic, strong) NSArray* optionExtensions;   // NSArray<NSArray<NSString*>*>
- (instancetype)initWithPanel:(NSOpenPanel*)panel
             optionContentTypes:(NSArray*)optionContentTypes
               optionExtensions:(NSArray*)optionExtensions;
- (void)onChange:(id)sender;
@end

@implementation MosaicOpenPanelFilterHandler
- (instancetype)initWithPanel:(NSOpenPanel*)panel
             optionContentTypes:(NSArray*)optionContentTypes
               optionExtensions:(NSArray*)optionExtensions
{
    if ((self = [super init]))
    {
        _panel = panel;
        _optionContentTypes = optionContentTypes;
        _optionExtensions = optionExtensions;
    }
    return self;
}

- (void)onChange:(id)sender
{
    NSPopUpButton* popup = (NSPopUpButton*)sender;
    NSInteger index = popup.indexOfSelectedItem;
    if (index <= 0)
    {
        // All files (no restriction)
        if (@available(macOS 12.0, *))
        {
            self.panel.allowedContentTypes = @[];
        }
        else
        {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
            [self.panel setAllowedFileTypes:nil];
#pragma clang diagnostic pop
        }
        return;
    }

    // Adjust for first entry being "All Files"
    NSUInteger arrayIndex = (NSUInteger)index - 1;
    if (@available(macOS 12.0, *))
    {
        NSArray* types = (arrayIndex < [self.optionContentTypes count]) ? [self.optionContentTypes objectAtIndex:arrayIndex] : @[];
        self.panel.allowedContentTypes = types;
    }
    else
    {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
        NSArray* exts = (arrayIndex < [self.optionExtensions count]) ? [self.optionExtensions objectAtIndex:arrayIndex] : nil;
        [self.panel setAllowedFileTypes:exts];
#pragma clang diagnostic pop
    }
}
@end



namespace Mosaic
{
    String nsStringToString(NSString* nsStr)
    {
        if (nsStr == nil)
        {
            return "";
        }

        char const* const cStr = [nsStr UTF8String];
        return cStr != nullptr ? String(cStr) : "";
    }

    NSString* stringToNSString(String const& str)
    {
        return [NSString stringWithUTF8String:str.asPointer()];
    }

    NSSize iconSizeToNSSize(SystemIconSize size)
    {
        switch (size)
        {
            case SystemIconSize::Small:
                return NSMakeSize(16.0, 16.0);
            case SystemIconSize::Medium:
                return NSMakeSize(32.0, 32.0);
            case SystemIconSize::Large:
                return NSMakeSize(48.0, 48.0);
            case SystemIconSize::ExtraLarge:
                return NSMakeSize(128.0, 128.0);
            default:
                return NSMakeSize(16.0, 16.0);
        }
    }

    MacSystemService::MacSystemService()
    {
    }

    MacSystemService::~MacSystemService()
    {
    }

    SystemIconInfo MacSystemService::getIconByPath(String const& filePath, SystemIconSize size) const
    {
        SystemIconInfo info;
        info.size = size;
        info.type = SystemIconType::File;

        void* const icon = getFileIconImpl(filePath, size);
        if (icon != nullptr)
        {
            info.handle = icon;
        }

        return info;
    }

    String MacSystemService::resolvePath(String const& inputPath) const
    {
        @autoreleasepool
        {
            if (inputPath.isEmpty())
            {
                return inputPath;
            }

            NSString* nsPath = stringToNSString(inputPath);
            if ([nsPath hasPrefix:@"~"]) {
                nsPath = [nsPath stringByExpandingTildeInPath];
            }

            const char* cpath = [nsPath fileSystemRepresentation];
            char resolved[PATH_MAX];
            if (realpath(cpath, resolved) != nullptr)
            {
                return String(resolved);
            }

            NSURL* url = [NSURL fileURLWithPath:nsPath];
            NSURL* standardized = [url URLByStandardizingPath];
            NSString* out = [standardized path];
            if (out == nil)
            {
                out = nsPath;
            }

            return nsStringToString(out);
        }
    }

    SystemIconInfo MacSystemService::getIconByExtension(String const& extension, SystemIconSize size) const
    {
        SystemIconInfo info;
        info.size = size;
        info.type = SystemIconType::File;

        void* const icon = extractIconFromExtension(extension, size);
        if (icon != nullptr)
        {
            info.handle = icon;
        }

        return info;
    }

    SystemIconInfo MacSystemService::getSystemIcon(SystemIconType type, SystemIconSize size) const
    {
        SystemIconInfo info;
        info.size = size;
        info.type = type;

        void* icon = nullptr;
        switch (type)
        {
            case SystemIconType::Directory:
                icon = getDirectoryIconImpl(size);
                break;
            case SystemIconType::Drive:
                icon = getVolumeIconImpl("/", size);
                break;
            case SystemIconType::Computer:
                icon = getSystemIconHandle("computer", size);
                break;
            case SystemIconType::File:
            default:
                icon = getSystemIconHandle("document", size);
                break;
        }

        if (icon != nullptr)
        {
            info.handle = icon;
        }

        return info;
    }

    void MacSystemService::releaseIcon(SystemIconInfo const& iconInfo)
    {
        if (iconInfo.handle != nullptr)
        {
            CFRelease(iconInfo.handle);
        }
    }

    String MacSystemService::getFileTypeDescription(String const& filePath) const
    {
        return getFileTypeDescriptionImpl(filePath);
    }

    String MacSystemService::getFileTypeDescriptionByExtension(String const& extension) const
    {
        @autoreleasepool
        {
            NSString* const nsExtension = stringToNSString(extension);
            NSString* const tempFileName = [NSString stringWithFormat:@"temp.%@", nsExtension];
            
            return getFileTypeDescriptionImpl(nsStringToString(tempFileName));
        }
    }

    Vector<String> MacSystemService::getAssociatedApplications(String const& filePath) const
    {
        return getAssociatedApplicationsImpl(filePath);
    }

    String MacSystemService::getDefaultApplication(String const& filePath) const
    {
        return getDefaultApplicationImpl(filePath);
    }

    String MacSystemService::getComputerName() const
    {
        @autoreleasepool
        {
            NSString* const computerName = [[NSHost currentHost] name];
            if (computerName != nil)
            {
                return nsStringToString(computerName);
            }
            
            // Fallback to system call
            struct utsname unameData;
            if (uname(&unameData) == 0)
            {
                return String(unameData.nodename);
            }
            
            return "";
        }
    }

    String MacSystemService::getUserName() const
    {
        @autoreleasepool
        {
            NSString* const userName = NSUserName();
            if (userName != nil)
            {
                return nsStringToString(userName);
            }
            
            return "";
        }
    }

    String MacSystemService::getSystemDirectory() const
    {
        return "/System";
    }

    String MacSystemService::getTempDirectory() const
    {
        @autoreleasepool
        {
            NSString* const tempDir = NSTemporaryDirectory();
            if (tempDir != nil)
            {
                return nsStringToString(tempDir);
            }
            
            return "/tmp";
        }
    }

    String MacSystemService::getExecutableDirectory() const
    {
        @autoreleasepool
        {
            NSString* const executablePath = [[NSBundle mainBundle] executablePath];
            if (executablePath != nil)
            {
                NSString* const directoryPath = [executablePath stringByDeletingLastPathComponent];
                return nsStringToString(directoryPath);
            }
            
            // Fallback: get executable path using POSIX method
            char buffer[PATH_MAX];
            uint32 size = sizeof(buffer);
            if (_NSGetExecutablePath(buffer, &size) == 0)
            {
                char* const resolvedPath = realpath(buffer, nullptr);
                if (resolvedPath != nullptr)
                {
                    String path(resolvedPath);
                    free(resolvedPath);
                    
                    size_t const lastSlash = path.findLastOf('/');

                    if (lastSlash != String::InvalidIndex)
                    {
                        return path.substring(0, lastSlash);
                    }
                }
            }
            
            return "";
        }
    }

    Vector<String> MacSystemService::getEnvironmentVariables() const
    {
        Vector<String> variables;
        
        @autoreleasepool
        {
            NSDictionary* const environment = [[NSProcessInfo processInfo] environment];

            for (NSString* key in environment)
            {
                String const keyStr = nsStringToString(key);
                String const valueStr = nsStringToString([environment objectForKey:key]);
                variables.append(keyStr + "=" + valueStr);
            }
        }
        
        return variables;
    }

    String MacSystemService::getEnvironmentVariable(String const& name) const
    {
        @autoreleasepool
        {
            NSString* const nsName = stringToNSString(name);
            NSString* const value = [[[NSProcessInfo processInfo] environment] objectForKey:nsName];
            
            if (value != nil)
            {
                return nsStringToString(value);
            }
            
            return "";
        }
    }

    bool MacSystemService::copyToClipboard(String const& text) const
    {
        @autoreleasepool
        {
            NSString* const nsText = stringToNSString(text);
            NSPasteboard* const pasteboard = [NSPasteboard generalPasteboard];
            
            [pasteboard clearContents];
            return [pasteboard setString:nsText forType:NSPasteboardTypeString];
        }
    }

    String MacSystemService::getClipboardText() const
    {
        @autoreleasepool
        {
            NSPasteboard* const pasteboard = [NSPasteboard generalPasteboard];
            NSString* const text = [pasteboard stringForType:NSPasteboardTypeString];
            
            if (text != nil)
            {
                return nsStringToString(text);
            }
            
            return "";
        }
    }

    bool MacSystemService::copyFilesToClipboard(Vector<String> const& filePaths) const
    {
        @autoreleasepool
        {
            NSMutableArray* const urls = [NSMutableArray arrayWithCapacity:filePaths.getCount()];
            
            for (String const& path : filePaths)
            {
                NSString* const nsPath = stringToNSString(path);
                NSURL* const url = [NSURL fileURLWithPath:nsPath];
                if (url != nil)
                {
                    [urls addObject:url];
                }
            }
            
            if ([urls count] == 0)
            {
                return false;
            }
            
            NSPasteboard* const pasteboard = [NSPasteboard generalPasteboard];
            [pasteboard clearContents];
            
            return [pasteboard writeObjects:urls];
        }
    }

    bool MacSystemService::copyImageToClipboard(Vector<uint8> const& pngBytes) const
    {
        @autoreleasepool
        {
            if (pngBytes.isEmpty())
            {
                return false;
            }

            NSData* const pngData = [NSData dataWithBytes:pngBytes.asPointer() length:pngBytes.getCount()];
            if (pngData == nil)
            {
                return false;
            }

            NSPasteboard* const pasteboard = [NSPasteboard generalPasteboard];
            [pasteboard clearContents];

            BOOL ok = [pasteboard setData:pngData forType:NSPasteboardTypePNG];

            // Also provide TIFF representation for apps that prefer it
            NSImage* const image = [[NSImage alloc] initWithData:pngData];
            if (image != nil)
            {
                NSData* const tiffData = [image TIFFRepresentation];
                if (tiffData != nil)
                {
                    [pasteboard setData:tiffData forType:NSPasteboardTypeTIFF];
                }
            }

            // Tag with self marker to disambiguate in monitor loop
            if (ok)
            {
                [pasteboard setString:@"MosaicSelf" forType:@"com.mosaic.selfMarker"];
            }

            return ok ? true : false;
        }
    }

    bool MacSystemService::setClipboardSelfMarker(String const& id) const
    {
        @autoreleasepool
        {
            NSPasteboard* const pasteboard = [NSPasteboard generalPasteboard];
            NSString* const nsId = stringToNSString(id);
            return [pasteboard setString:nsId forType:@"com.mosaic.selfMarker"];
        }
    }

    String MacSystemService::getClipboardSelfMarker() const
    {
        @autoreleasepool
        {
            NSPasteboard* const pasteboard = [NSPasteboard generalPasteboard];
            NSString* const nsVal = [pasteboard stringForType:@"com.mosaic.selfMarker"];
            if (nsVal)
            {
                return nsStringToString(nsVal);
            }

            return "";
        }
    }

    bool MacSystemService::hasClipboardFiles() const
    {
        @autoreleasepool
        {
            NSPasteboard* const pasteboard = [NSPasteboard generalPasteboard];
            return [pasteboard canReadObjectForClasses:@[[NSURL class]] options:@{NSPasteboardURLReadingFileURLsOnlyKey: @YES}];
        }
    }

    Vector<String> MacSystemService::getClipboardFiles() const
    {
        Vector<String> filePaths;
        
        @autoreleasepool
        {
            NSPasteboard* const pasteboard = [NSPasteboard generalPasteboard];
            NSArray* const urls = [pasteboard readObjectsForClasses:@[[NSURL class]] options:@{NSPasteboardURLReadingFileURLsOnlyKey: @YES}];
            
            for (NSURL* url in urls)
            {
                if ([url isFileURL])
                {
                    NSString* const path = [url path];

                    if (path != nil)
                    {
                        filePaths.append(nsStringToString(path));
                    }
                }
            }
        }
        
        return filePaths;
    }

    uint64_t MacSystemService::getClipboardSequenceNumber() const
    {
        @autoreleasepool
        {
            NSPasteboard* const pasteboard = [NSPasteboard generalPasteboard];
            // changeCount increases whenever contents change
            NSInteger const count = pasteboard.changeCount;
            return static_cast<uint64_t>(count);
        }
    }

    bool MacSystemService::hasClipboardImage() const
    {
        @autoreleasepool
        {
            NSPasteboard* const pasteboard = [NSPasteboard generalPasteboard];
            NSArray<NSPasteboardType>* types = [pasteboard types];
            if ([types containsObject:NSPasteboardTypePNG] ||
                [types containsObject:NSPasteboardTypeTIFF])
            {
                return true;
            }

            return false;
        }
    }

    Vector<uint8> MacSystemService::getClipboardImagePNG() const
    {
        Vector<uint8> out;
        @autoreleasepool
        {
            NSPasteboard* const pasteboard = [NSPasteboard generalPasteboard];
            NSImage* const image = [[NSImage alloc] initWithPasteboard:pasteboard];
            if (image == nil)
            {
                return out;
            }
            NSArray* representations = [image representations];
            NSBitmapImageRep* bitmapRep = nil;

            for (NSImageRep* rep in representations)
            {
                if ([rep isKindOfClass:[NSBitmapImageRep class]])
                {
                    bitmapRep = (NSBitmapImageRep*)rep;
                    break;
                }
            }

            if (bitmapRep == nil)
            {
                bitmapRep = [NSBitmapImageRep imageRepWithData:[image TIFFRepresentation]];
                if (bitmapRep == nil)
                {
                    return out;
                }
            }
            NSData* pngData = [bitmapRep representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
            if (pngData != nil)
            {
                out.resize([pngData length]);
                memcpy(out.asMutablePointer(), [pngData bytes], out.getCount());
            }
        }
        return out;
    }

    SystemService::AppInfo MacSystemService::getLikelyClipboardSourceApp() const
    {
        @autoreleasepool
        {
            SystemService::AppInfo info;
            NSRunningApplication* app = [[NSWorkspace sharedWorkspace] frontmostApplication];
            if (app)
            {
                info.id = nsStringToString(app.bundleIdentifier);
                info.name = nsStringToString(app.localizedName);
                NSImage* icon = app.icon;
                if (icon)
                {
                    NSBitmapImageRep* bitmapRep = nil;

                    for (NSImageRep* rep in [icon representations])
                    {
                        if ([rep isKindOfClass:[NSBitmapImageRep class]]) { bitmapRep = (NSBitmapImageRep*)rep; break; }
                    }

                    if (!bitmapRep)
                    {
                        bitmapRep = [NSBitmapImageRep imageRepWithData:[icon TIFFRepresentation]];
                    }

                    if (bitmapRep)
                    {
                        NSData* pngData = [bitmapRep representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
                        if (pngData)
                        {
                            info.iconPng.resize([pngData length]);
                            memcpy(info.iconPng.asMutablePointer(), [pngData bytes], info.iconPng.getCount());
                        }
                    }
                }
            }

            return info;
        }
    }

    bool MacSystemService::openFile(String const& filePath) const
    {
        return openFileImpl(filePath);
    }

    bool MacSystemService::openFileWith(String const& filePath, String const& applicationPath) const
    {
        return openFileWithImpl(filePath, applicationPath);
    }

    bool MacSystemService::openFileAtLine(String const& filePath, int lineNumber) const
    {
        return openFileAtLineImpl(filePath, lineNumber);
    }

    bool MacSystemService::executeCommand(String const& command, Vector<String> const& arguments) const
    {
        return executeCommandImpl(command, arguments);
    }

    bool MacSystemService::openUrl(String const& url) const
    {
        return openUrlImpl(url);
    }

    bool MacSystemService::openDirectory(String const& directoryPath) const
    {
        return openDirectoryImpl(directoryPath);
    }

    bool MacSystemService::showInFileExplorer(String const& filePath) const
    {
        return showInFinderImpl(filePath);
    }

    bool MacSystemService::showFileProperties(String const& filePath) const
    {
        @autoreleasepool
        {
            NSString* const nsPath = stringToNSString(filePath);
            
            // Use NSAppleScript to tell Finder to show Get Info dialog
            NSString* const scriptSource = [NSString stringWithFormat:
                @"tell application \"Finder\"\n"
                @"activate\n"
                @"open information window of (POSIX file \"%@\")\n"
                @"end tell", 
                nsPath];
            
            NSAppleScript* const script = [[NSAppleScript alloc] initWithSource:scriptSource];
            if (script == nil)
            {
                return false;
            }
            
            NSDictionary* errorDict = nil;
            NSAppleEventDescriptor* const result = [script executeAndReturnError:&errorDict];
            
            if (errorDict != nil)
            {
                // Log error if needed for debugging
                // NSLog(@"AppleScript error: %@", errorDict);
                return false;
            }
            
            return (result != nil);
        }
    }

    String MacSystemService::showOpenFileDialog(
        String const& title,
        String const& defaultPath,
        Vector<std::pair<String, String>> const& filters) const
    {
        return showOpenFileDialogImpl(title, defaultPath, filters);
    }

    String MacSystemService::showSaveFileDialog(
        String const& title,
        String const& defaultPath,
        Vector<std::pair<String, String>> const& filters) const
    {
        return showSaveFileDialogImpl(title, defaultPath, filters);
    }

    String MacSystemService::showSelectDirectoryDialog(
        String const& title,
        String const& defaultPath) const
    {
        return showDirectoryDialogImpl(title, defaultPath);
    }

    void* MacSystemService::extractIconFromFile(String const& filePath, SystemIconSize size) const
    {
        return getFileIconImpl(filePath, size);
    }

    void* MacSystemService::extractIconFromExtension(String const& extension, SystemIconSize size) const
    {
        @autoreleasepool
        {
            // Create a temporary file path with the extension
            NSString* const nsExtension = stringToNSString(extension);
            NSString* const tempPath = [NSString stringWithFormat:@"/tmp/mosaic_temp.%@", nsExtension];
            
            return getFileIconImpl(nsStringToString(tempPath), size);
        }
    }

    void* MacSystemService::getSystemIconHandle(String const& iconName, SystemIconSize size) const
    {
        @autoreleasepool
        {
            NSImage* image = nil;
            NSSize const nsSize = iconSizeToNSSize(size);
            
            // Map common icon names to system icons
            if (iconName == "folder")
            {
                if (@available(macOS 12.0, *))
                {
                    UTType *folderType = [UTType typeWithIdentifier:@"public.folder"];
                    image = [[NSWorkspace sharedWorkspace] iconForContentType:folderType];
                }
                else
                {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
                    image = [[NSWorkspace sharedWorkspace] iconForFileType:NSFileTypeForHFSTypeCode(kGenericFolderIcon)];
#pragma clang diagnostic pop
                }
            }
            else if (iconName == "document")
            {
                if (@available(macOS 12.0, *))
                {
                    UTType *documentType = [UTType typeWithIdentifier:@"public.content"];
                    image = [[NSWorkspace sharedWorkspace] iconForContentType:documentType];
                }
                else
                {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
                    image = [[NSWorkspace sharedWorkspace] iconForFileType:NSFileTypeForHFSTypeCode(kGenericDocumentIcon)];
#pragma clang diagnostic pop
                }
            }
            else if (iconName == "application")
            {
                if (@available(macOS 12.0, *))
                {
                    UTType *appType = [UTType typeWithIdentifier:@"com.apple.application"];
                    image = [[NSWorkspace sharedWorkspace] iconForContentType:appType];
                }
                else
                {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
                    image = [[NSWorkspace sharedWorkspace] iconForFileType:NSFileTypeForHFSTypeCode(kGenericApplicationIcon)];
#pragma clang diagnostic pop
                }
            }
            else if (iconName == "computer")
            {
                image = [NSImage imageNamed:NSImageNameComputer];
            }
            else
            {
                // Try to get system image by name
                image = [NSImage imageNamed:stringToNSString(iconName)];
            }
            
            if (image != nil)
            {
                [image setSize:nsSize];
                NSRect rect = NSMakeRect(0, 0, nsSize.width, nsSize.height);
                CGImageRef cgImage = [image CGImageForProposedRect:&rect context:nil hints:nil];
                if (cgImage != NULL)
                {
                    CFRetain(cgImage);
                    return (void*)cgImage;
                }
            }
            
            return nullptr;
        }
    }

    // Objective-C implementation methods

    void* MacSystemService::getFileIconImpl(String const& filePath, SystemIconSize size) const
    {
        @autoreleasepool
        {
            NSString* const nsPath = stringToNSString(filePath);
            NSImage* const image = [[NSWorkspace sharedWorkspace] iconForFile:nsPath];
            
            if (image != nil)
            {
                NSSize const nsSize = iconSizeToNSSize(size);
                [image setSize:nsSize];

                NSRect rect = NSMakeRect(0, 0, nsSize.width, nsSize.height);
                CGImageRef cgImage = [image CGImageForProposedRect:&rect context:nil hints:nil];
                if (cgImage != NULL)
                {
                    CFRetain(cgImage);
                    return (void*)cgImage;
                }
            }
            
            return nullptr;
        }
    }

    void* MacSystemService::getDirectoryIconImpl(SystemIconSize size) const
    {
        @autoreleasepool
        {
            NSImage* image = nil;
            if (@available(macOS 12.0, *))
            {
                UTType *folderType = [UTType typeWithIdentifier:@"public.folder"];
                image = [[NSWorkspace sharedWorkspace] iconForContentType:folderType];
            }
            else
            {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
                image = [[NSWorkspace sharedWorkspace] iconForFileType:NSFileTypeForHFSTypeCode(kGenericFolderIcon)];
#pragma clang diagnostic pop
            }
            
            if (image != nil)
            {
                NSSize const nsSize = iconSizeToNSSize(size);
                [image setSize:nsSize];

                NSRect rect = NSMakeRect(0, 0, nsSize.width, nsSize.height);
                CGImageRef cgImage = [image CGImageForProposedRect:&rect context:nil hints:nil];

                if (cgImage != NULL)
                {
                    CFRetain(cgImage);
                    return (void*)cgImage;
                }
            }
            
            return nullptr;
        }
    }

    void* MacSystemService::getVolumeIconImpl(String const& volumePath, SystemIconSize size) const
    {
        @autoreleasepool
        {
            NSString* const nsPath = stringToNSString(volumePath);
            NSImage* const image = [[NSWorkspace sharedWorkspace] iconForFile:nsPath];
            
            if (image != nil)
            {
                NSSize const nsSize = iconSizeToNSSize(size);
                [image setSize:nsSize];
                NSRect rect = NSMakeRect(0, 0, nsSize.width, nsSize.height);
                CGImageRef cgImage = [image CGImageForProposedRect:&rect context:nil hints:nil];
                if (cgImage != NULL)
                {
                    CFRetain(cgImage);
                    return (void*)cgImage;
                }
            }
            
            return nullptr;
        }
    }

    String MacSystemService::getFileTypeDescriptionImpl(String const& filePath) const
    {
        @autoreleasepool
        {
            NSString* const nsPath = stringToNSString(filePath);
            NSString* description = nil;
            
            if (@available(macOS 12.0, *))
            {
                NSURL* fileURL = [NSURL fileURLWithPath:nsPath];
                UTType* contentType = nil;
                [fileURL getResourceValue:&contentType forKey:NSURLContentTypeKey error:nil];
                if (contentType)
                {
                    description = contentType.localizedDescription;
                }
            }
            else
            {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
                description = [[NSWorkspace sharedWorkspace] localizedDescriptionForType:
                    [[NSWorkspace sharedWorkspace] typeOfFile:nsPath error:nil]];
#pragma clang diagnostic pop
            }
            
            if (description != nil)
            {
                return nsStringToString(description);
            }
            
            return "";
        }
    }

    Vector<String> MacSystemService::getAssociatedApplicationsImpl(String const& filePath) const
    {
        Vector<String> applications;
        
        @autoreleasepool
        {
            NSString* const nsPath = stringToNSString(filePath);
            NSURL* const url = [NSURL fileURLWithPath:nsPath];
            
            if (url != nil)
            {
                CFArrayRef cfAppURLs = LSCopyApplicationURLsForURL((__bridge CFURLRef)url, kLSRolesAll);
                NSArray* const appURLs = (__bridge NSArray*)cfAppURLs;
                
                for (NSURL* appURL in appURLs)
                {
                    if (appURL != nil)
                    {
                        applications.append(nsStringToString([appURL path]));
                    }
                }
                
                // Release the CFArray
                if (cfAppURLs)
                {
                    CFRelease(cfAppURLs);
                }
            }
        }
        
        return applications;
    }

    String MacSystemService::getDefaultApplicationImpl(String const& filePath) const
    {
        @autoreleasepool
        {
            NSString* const nsPath = stringToNSString(filePath);
            NSURL* const url = [NSURL fileURLWithPath:nsPath];
            
            if (url != nil)
            {
                NSURL* const appURL = [[NSWorkspace sharedWorkspace] URLForApplicationToOpenURL:url];
                
                if (appURL != nil)
                {
                    return nsStringToString([appURL path]);
                }
            }
            
            return "";
        }
    }

    bool MacSystemService::openFileImpl(String const& filePath) const
    {
        @autoreleasepool
        {
            NSString* const nsPath = stringToNSString(filePath);
            NSURL* const fileURL = [NSURL fileURLWithPath:nsPath];
            
            if (@available(macOS 11.0, *))
            {
                return [[NSWorkspace sharedWorkspace] openURL:fileURL];
            }
            else
            {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
                return [[NSWorkspace sharedWorkspace] openFile:nsPath];
#pragma clang diagnostic pop
            }
        }
    }

    bool MacSystemService::openUrlImpl(String const& url) const
    {
        @autoreleasepool
        {
            NSString* const nsUrlString = stringToNSString(url);
            if (nsUrlString == nil)
            {
                return false;
            }

            NSURL* const nsUrl = [NSURL URLWithString:nsUrlString];
            if (nsUrl == nil)
            {
                return false;
            }

            if (@available(macOS 11.0, *))
            {
                return [[NSWorkspace sharedWorkspace] openURL:nsUrl];
            }
            else
            {
                // Fallback path for older macOS
                return [[NSWorkspace sharedWorkspace] openURL:nsUrl];
            }
        }
    }

    bool MacSystemService::openFileWithImpl(String const& filePath, String const& applicationPath) const
    {
        @autoreleasepool
        {
            NSString* const nsFilePath = stringToNSString(filePath);
            NSString* const nsAppPath = stringToNSString(applicationPath);
            NSURL* const fileURL = [NSURL fileURLWithPath:nsFilePath];
            NSURL* const appURL = [NSURL fileURLWithPath:nsAppPath];
            
            if (@available(macOS 11.0, *))
            {
                NSWorkspaceOpenConfiguration* configuration = [NSWorkspaceOpenConfiguration configuration];
                [[NSWorkspace sharedWorkspace] openURLs:@[fileURL] withApplicationAtURL:appURL configuration:configuration completionHandler:nil];
                return YES; // Note: Modern API doesn't return immediate success status
            }
            else
            {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
                return [[NSWorkspace sharedWorkspace] openFile:nsFilePath withApplication:nsAppPath];
#pragma clang diagnostic pop
            }
        }
    }

    bool MacSystemService::executeCommandImpl(String const& command, Vector<String> const& arguments) const
    {
        @autoreleasepool
        {
            NSMutableArray<NSString*>* args = [NSMutableArray arrayWithCapacity:arguments.getCount()];

            for (const auto& arg : arguments)
            {
                [args addObject:stringToNSString(arg)];
            }
            
            NSTask* task = [[NSTask alloc] init];
            task.launchPath = stringToNSString(command);
            task.arguments = args;
            
            @try
            {
                [task launch];
                return YES;
            }
            @catch (NSException* exception)
            {
                return NO;
            }
        }
    }

    bool MacSystemService::openFileAtLineImpl(String const& filePath, int lineNumber) const
    {
        @autoreleasepool
        {
            NSString* nsFilePath = stringToNSString(filePath);
            NSURL* fileURL = [NSURL fileURLWithPath:nsFilePath];
            
            // Get the default application for this file type (modern API)
            NSURL* defaultAppURL = [[NSWorkspace sharedWorkspace] URLForApplicationToOpenURL:fileURL];
            
            if (defaultAppURL != nil)
            {
                NSString* defaultAppPath = [defaultAppURL path];
                NSString* defaultAppName = [[defaultAppPath lastPathComponent] stringByDeletingPathExtension];
                
                // Try to open with line number support for known apps
                String command;
                Vector<String> arguments;
                
                if ([defaultAppName isEqualToString:@"Xcode"])
                {
                    // Use xed command for Xcode
                    command = "/usr/bin/xed";
                    arguments = {"-l", StringUtilities::toString(lineNumber), filePath};
                }
                else if ([defaultAppName isEqualToString:@"Visual Studio Code"] || 
                        [defaultAppName isEqualToString:@"Code"] ||
                        [defaultAppName isEqualToString:@"Cursor"])
                {
                    // Determine which command to look for
                    String commandName = [defaultAppName isEqualToString:@"Cursor"] ? "cursor" : "code";
                    
                    // Try to find the command using 'which'
                    NSTask* whichTask = [[NSTask alloc] init];
                    whichTask.launchPath = @"/usr/bin/which";
                    whichTask.arguments = @[stringToNSString(commandName)];
                    whichTask.standardOutput = [NSPipe pipe];
                    whichTask.standardError = [NSPipe pipe];
                    
                    @try
                    {
                        [whichTask launch];
                        [whichTask waitUntilExit];
                        
                        if (whichTask.terminationStatus == 0)
                        {
                            NSFileHandle* handle = [whichTask.standardOutput fileHandleForReading];
                            NSData* data = [handle readDataToEndOfFile];
                            
                            NSString* result = [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding];
                            NSString* trimmedResult = [result stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]];
                            
                            // Copy the string data immediately to avoid memory issues
                            command = String([trimmedResult UTF8String]);
                            [result release];
                        }
                    }
                    @catch (NSException* exception)
                    {
                        // Continue without which result
                    }
                    
                    // If not found via which, try common locations
                    if (command.isEmpty())
                    {
                        // Try common locations
                        Vector<String> commonPaths = {
                            "/usr/local/bin/" + commandName,
                            "/opt/homebrew/bin/" + commandName
                        };
                        
                        for (const auto& path : commonPaths)
                        {
                            if ([[NSFileManager defaultManager] fileExistsAtPath:stringToNSString(path)])
                            {
                                command = path;
                                break;
                            }
                        }
                    }
                    
                    if (!command.isEmpty())
                    {
                        arguments = {"--goto", filePath + ":" + StringUtilities::toString(lineNumber)};
                    }
                }
                
                
                // If we have a command with line number support, try it
                if (!command.isEmpty() && !arguments.isEmpty())
                {
                    if (executeCommandImpl(command, arguments))
                    {
                        return YES;
                    }
                }
            }
            
            // Fallback: open with default app (no line number support)
            return openFileImpl(filePath);
        }
    }

    bool MacSystemService::openDirectoryImpl(String const& directoryPath) const
    {
        @autoreleasepool
        {
            NSString* const nsPath = stringToNSString(directoryPath);
            NSURL* const dirURL = [NSURL fileURLWithPath:nsPath];
            
            if (@available(macOS 11.0, *))
            {
                return [[NSWorkspace sharedWorkspace] openURL:dirURL];
            }
            else
            {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
                return [[NSWorkspace sharedWorkspace] openFile:nsPath];
#pragma clang diagnostic pop
            }
        }
    }

    bool MacSystemService::showInFinderImpl(String const& filePath) const
    {
        @autoreleasepool
        {
            NSString* const nsPath = stringToNSString(filePath);
            NSURL* const url = [NSURL fileURLWithPath:nsPath];
            
            if (url != nil)
            {
                NSArray* const urlArray = @[url];
                [[NSWorkspace sharedWorkspace] activateFileViewerSelectingURLs:urlArray];
                return true;
            }
            
            return false;
        }
    }

    bool MacSystemService::openTerminalAtImpl(String const& directoryPath) const
    {
        @autoreleasepool
        {
            NSString* const nsPath = stringToNSString(directoryPath);
            // Escape quotes and wrap path in quotes for shell command
            NSString* const escapedPath = [nsPath stringByReplacingOccurrencesOfString:@"\"" withString:@"\\\""];
            NSString* const script = [NSString stringWithFormat:@"tell application \"Terminal\"\nactivate\ndo script \"cd \\\"%@\\\"\"\nend tell", escapedPath];
            NSAppleScript* const appleScript = [[NSAppleScript alloc] initWithSource:script];
            NSDictionary* errorInfo = nil;
            NSAppleEventDescriptor* const result = [appleScript executeAndReturnError:&errorInfo];
            (void)result;
            return errorInfo == nil;
        }
    }

    bool MacSystemService::quitProcessImpl(int pid) const
    {
        @autoreleasepool
        {
            if (pid <= 0)
            {
                return false;
            }
            NSRunningApplication* app = [NSRunningApplication runningApplicationWithProcessIdentifier:pid];
            if (app != nil)
            {
                if ([app terminate])
                {
                    return true;
                }
            }
            int rc = kill(pid, SIGTERM);
            return (rc == 0);
        }
    }

    bool MacSystemService::openTerminalAt(String const& directoryPath) const
    {
        return openTerminalAtImpl(directoryPath);
    }

    bool MacSystemService::quitProcess(int pid) const
    {
        return quitProcessImpl(pid);
    }

    bool MacSystemService::forceQuitProcessImpl(int pid) const
    {
        @autoreleasepool
        {
            if (pid <= 0)
            {
                return false;
            }
            NSRunningApplication* app = [NSRunningApplication runningApplicationWithProcessIdentifier:pid];
            if (app != nil)
            {
                if ([app forceTerminate])
                {
                    return true;
                }
            }
            int rc = kill(pid, SIGKILL);
            return (rc == 0);
        }
    }

    bool MacSystemService::forceQuitProcess(int pid) const
    {
        return forceQuitProcessImpl(pid);
    }

    String MacSystemService::getKnownFolderPath(KnownFolder folder) const
    {
        @autoreleasepool
        {
            NSString* home = NSHomeDirectory();
            String const homeStr = nsStringToString(home);
            switch (folder)
            {
                case KnownFolder::Desktop:
                    return homeStr + "/Desktop";
                case KnownFolder::Documents:
                    return homeStr + "/Documents";
                case KnownFolder::Downloads:
                    return homeStr + "/Downloads";
                case KnownFolder::Pictures:
                    return homeStr + "/Pictures";
                case KnownFolder::Music:
                    return homeStr + "/Music";
                case KnownFolder::VideosOrMovies:
                    return homeStr + "/Movies";
                case KnownFolder::Home:
                    return homeStr;
                default:
                    return "";
            }
        }
    }

    String MacSystemService::getAppDataDirectory(String const& appName) const
    {
        @autoreleasepool
        {
            NSString* home = NSHomeDirectory();
            String base = nsStringToString(home);
            String result = base + "/Library/Application Support/" + appName;
            return result;
        }
    }

    String MacSystemService::showOpenFileDialogImpl(
        String const& title,
        String const& defaultPath,
        Vector<std::pair<String, String>> const& filters) const
    {
        @autoreleasepool
        {
            NSOpenPanel* const panel = [NSOpenPanel openPanel];
            
            [panel setTitle:stringToNSString(title)];
            [panel setCanChooseFiles:YES];
            [panel setCanChooseDirectories:NO];
            [panel setAllowsMultipleSelection:NO];
            
            if (!defaultPath.isEmpty())
            {
                NSURL* const defaultURL = [NSURL fileURLWithPath:stringToNSString(defaultPath)];
                [panel setDirectoryURL:defaultURL];
            }
            
            // Build a filter selection accessory if filters are provided
            if (!filters.isEmpty())
            {
                // Group extensions by description label
                NSMutableDictionary<NSString*, NSMutableArray<NSString*>*>* groups = [NSMutableDictionary dictionary];
                for (auto const& pair : filters)
                {
                    NSString* label = stringToNSString(pair.first);
                    NSString* ext = stringToNSString(pair.second);

                    if (ext.length == 0)
                        continue;
                    NSMutableArray<NSString*>* arr = [groups objectForKey:label];

                    if (arr == nil)
                    {
                        arr = [NSMutableArray array];
                        [groups setObject:arr forKey:label];
                    }

                    if (![arr containsObject:ext])
                        [arr addObject:ext];
                }

                // Prepare options
                NSMutableArray* optionTitles = [NSMutableArray array];
                NSMutableArray* optionExtArrays = [NSMutableArray array];
                NSMutableArray* optionTypeArrays = [NSMutableArray array];

                for (NSString* key in groups)
                {
                    NSArray<NSString*>* exts = [groups objectForKey:key];
                    [optionTitles addObject:key];
                    [optionExtArrays addObject:exts];

                    if (@available(macOS 12.0, *))
                    {
                        NSMutableArray<UTType*>* t = [NSMutableArray array];
                        for (NSString* e in exts)
                        {
                            UTType* type = [UTType typeWithFilenameExtension:e];

                            if (type)
                                [t addObject:type];
                        }
                        [optionTypeArrays addObject:t];
                    }
                }

                // Create accessory with popup
                NSView* accessory = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, 280, 26)];
                NSPopUpButton* popup = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(0, 0, 260, 26) pullsDown:NO];
                [popup addItemWithTitle:@"All Files (*)"]; // index 0 => no restriction
                for (NSString* title in optionTitles)
                {
                    [popup addItemWithTitle:title];
                }
                [accessory addSubview:popup];
                [panel setAccessoryView:accessory];

                MosaicOpenPanelFilterHandler* handler = [[MosaicOpenPanelFilterHandler alloc] initWithPanel:panel optionContentTypes:optionTypeArrays optionExtensions:optionExtArrays];
                [popup setTarget:handler];
                [popup setAction:@selector(onChange:)];
                [popup selectItemAtIndex:0];
                // Retain handler for the lifetime of the panel
                objc_setAssociatedObject(panel, &kMosaicOpenPanelFilterHandlerKey, handler, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
            }
            
            NSModalResponse const result = [panel runModal];
            if (result == NSModalResponseOK)
            {
                NSURL* const selectedURL = [[panel URLs] firstObject];
                if (selectedURL != nil)
                {
                    return nsStringToString([selectedURL path]);
                }
            }
            
            return "";
        }
    }

    String MacSystemService::showSaveFileDialogImpl(
        String const& title,
        String const& defaultPath,
        Vector<std::pair<String, String>> const& filters) const
    {
        @autoreleasepool
        {
            NSSavePanel* const panel = [NSSavePanel savePanel];
            
            [panel setTitle:stringToNSString(title)];
            
            if (!defaultPath.isEmpty())
            {
                NSString* const nsDefault = stringToNSString(defaultPath);
                // If defaultPath looks like a path (contains '/'), split directory and filename
                if ([nsDefault containsString:@"/"] || [nsDefault hasPrefix:@"/"])
                {
                    NSString* const dir = [nsDefault stringByDeletingLastPathComponent];
                    NSString* const name = [nsDefault lastPathComponent];

                    if (dir.length > 0)
                    {
                        NSURL* const defaultURL = [NSURL fileURLWithPath:dir];
                        [panel setDirectoryURL:defaultURL];
                    }

                    if (name.length > 0)
                    {
                        [panel setNameFieldStringValue:name];
                    }
                }
                else
                {
                    // Treat as default filename only
                    [panel setNameFieldStringValue:nsDefault];
                }
            }
            
            // Convert filters to file types
            if (!filters.isEmpty())
            {
                NSMutableArray* const allowedTypes = [NSMutableArray array];
                
                for (auto const& [description, extension] : filters)
                {
                    // Extensions are now passed as clean strings (no wildcards)
                    if (!extension.isEmpty())
                    {
                        [allowedTypes addObject:stringToNSString(extension)];
                    }
                }
                
                // Set specific file type filters if we have any
                if ([allowedTypes count] > 0)
                {
                    if (@available(macOS 12.0, *))
                    {
                        NSMutableArray<UTType*>* contentTypes = [NSMutableArray array];
                        for (NSString* extension in allowedTypes)
                        {
                            UTType* type = [UTType typeWithFilenameExtension:extension];

                            if (type)
                            {
                                [contentTypes addObject:type];
                            }
                        }
                        panel.allowedContentTypes = contentTypes;
                    }
                    else
                    {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
                        [panel setAllowedFileTypes:allowedTypes];
#pragma clang diagnostic pop
                    }
                }
            }
            
            // The native panel already supports choosing other file types when appropriate.
            
            NSModalResponse const result = [panel runModal];
            if (result == NSModalResponseOK)
            {
                NSURL* const selectedURL = [panel URL];
                if (selectedURL != nil)
                {
                    return nsStringToString([selectedURL path]);
                }
            }
            
            return "";
        }
    }

    String MacSystemService::showDirectoryDialogImpl(
        String const& title,
        String const& defaultPath) const
    {
        @autoreleasepool
        {
            NSOpenPanel* const panel = [NSOpenPanel openPanel];
            
            [panel setTitle:stringToNSString(title)];
            [panel setCanChooseFiles:NO];
            [panel setCanChooseDirectories:YES];
            [panel setAllowsMultipleSelection:NO];
            
            if (!defaultPath.isEmpty())
            {
                NSURL* const defaultURL = [NSURL fileURLWithPath:stringToNSString(defaultPath)];
                [panel setDirectoryURL:defaultURL];
            }
            
            NSModalResponse const result = [panel runModal];
            if (result == NSModalResponseOK)
            {
                NSURL* const selectedURL = [[panel URLs] firstObject];
                if (selectedURL != nil)
                {
                    return nsStringToString([selectedURL path]);
                }
            }
            
            return "";
        }
    }

    bool MacSystemService::moveToTrash(String const& filePath) const
    {
        @autoreleasepool
        {
            NSString* const nsPath = stringToNSString(filePath);
            NSURL* const fileURL = [NSURL fileURLWithPath:nsPath];
            
            if (fileURL == nil)
            {
                return false;
            }
            
            NSFileManager* const fileManager = [NSFileManager defaultManager];
            NSError* error = nil;
            
            // Use the modern trash method available in macOS 10.8+
            NSURL* resultingURL = nil;
            BOOL success = [fileManager trashItemAtURL:fileURL 
                                      resultingItemURL:&resultingURL 
                                                 error:&error];
            
            return success;
        }
    }

    String MacSystemService::getContentDirectory() const
    {
        String const executableDir = getExecutableDirectory();
        
#if defined(MOSAIC_MACOS_BUNDLE)
        // Check if we're in a bundle structure (path contains .app/Contents/MacOS)
        if (executableDir.findFirst(".app/Contents/MacOS") != String::InvalidIndex)
        {
            // We're in a bundle - use Resources directory
            std::filesystem::path bundleDir = std::filesystem::path(executableDir).parent_path(); // Remove "MacOS"
            return (bundleDir / "Resources" / "Content").string();
        }
        else
        {
            // Development build - use executable directory
            return (std::filesystem::path(executableDir) / "Content").string();
        }
#else
        return (std::filesystem::path(std::string(executableDir)) / "Content").string();
#endif
    }

    String MacSystemService::getResourcePath(String const& relativePath) const
    {
        std::filesystem::path contentDir = std::string(getContentDirectory());
        return (contentDir / std::string(relativePath)).string();
    }

    String MacSystemService::getExtensionsDirectory() const
    {
        String const executableDir = getExecutableDirectory();
        
#if defined(MOSAIC_MACOS_BUNDLE)
        // Check if we're in a bundle structure (path contains .app/Contents/MacOS)
        if (executableDir.findFirst(".app/Contents/MacOS") != String::InvalidIndex)
        {
            // We're in a bundle - use Resources directory
            std::filesystem::path bundleDir = std::filesystem::path(executableDir).parent_path(); // Remove "MacOS"
            return (bundleDir / "Resources" / "Extensions").string();
        }
        else
        {
            // Development build - use executable directory
            return (std::filesystem::path(executableDir) / "Extensions").string();
        }
#else
        return (std::filesystem::path(std::string(executableDir)) / "Extensions").string();
#endif
    }

    Color MacSystemService::getSystemAccentColor() const
    {
        @autoreleasepool {
            // Get system accent color on macOS 10.14+
            if (@available(macOS 10.14, *)) {
                NSColor* accentColor = [NSColor controlAccentColor];
                NSColor* rgbColor = [accentColor colorUsingColorSpace:[NSColorSpace sRGBColorSpace]];
                if (rgbColor) {
                    CGFloat r, g, b, a;
                    [rgbColor getRed:&r green:&g blue:&b alpha:&a];
                    return Color::fromRGBA(
                        static_cast<uint8>(r * 255),
                        static_cast<uint8>(g * 255), 
                        static_cast<uint8>(b * 255),
                        static_cast<uint8>(a * 255)
                    );
                }
            }
        }
        // Fallback to macOS default blue for older versions
        return Color::fromRGB(0, 122, 255); // macOS system blue
    }

    SystemService::ColorScheme MacSystemService::getSystemColorScheme() const
    {
        @autoreleasepool {
            // Available on macOS 10.14+ (Mojave)
            if (@available(macOS 10.14, *)) {
                NSString* interfaceStyle = [[NSUserDefaults standardUserDefaults] stringForKey:@"AppleInterfaceStyle"];
                
                if (interfaceStyle && [interfaceStyle isEqualToString:@"Dark"]) {
                    return ColorScheme::Dark;
                } else {
                    return ColorScheme::Light;
                }
            }
        }
        // Pre-Mojave versions only supported light mode
        return ColorScheme::Light;
    }

    bool MacSystemService::isSystemHighContrastEnabled() const
    {
        @autoreleasepool {
            // Check if Increase Contrast accessibility feature is enabled
            return [[NSWorkspace sharedWorkspace] accessibilityDisplayShouldIncreaseContrast];
        }
    }

    bool MacSystemService::toggleFullScreen()
    {
        @autoreleasepool
        {
            // Get the application's main window using native macOS API
            NSApplication* app = [NSApplication sharedApplication];
            NSWindow* mainWindow = [app mainWindow];
            
            if (mainWindow == nil)
            {
                // If no main window, try to get the key window
                mainWindow = [app keyWindow];
            }
            
            if (mainWindow == nil)
            {
                return false;
            }

            // Toggle fullscreen using native macOS API
            [mainWindow toggleFullScreen:nil];
            return true;
        }
    }

    bool MacSystemService::enterFullScreen()
    {
        @autoreleasepool
        {
            NSApplication* app = [NSApplication sharedApplication];
            NSWindow* mainWindow = [app mainWindow];
            if (mainWindow == nil)
            {
                mainWindow = [app keyWindow];
            }

            if (mainWindow == nil)
            {
                return false;
            }

            if (([mainWindow styleMask] & NSWindowStyleMaskFullScreen) == 0)
            {
                [mainWindow toggleFullScreen:nil];
            }

            return true;
        }
    }

    bool MacSystemService::exitFullScreen()
    {
        @autoreleasepool
        {
            NSApplication* app = [NSApplication sharedApplication];
            NSWindow* mainWindow = [app mainWindow];
            if (mainWindow == nil)
            {
                mainWindow = [app keyWindow];
            }

            if (mainWindow == nil)
            {
                return false;
            }

            if (([mainWindow styleMask] & NSWindowStyleMaskFullScreen) != 0)
            {
                [mainWindow toggleFullScreen:nil];
            }

            return true;
        }
    }

    bool MacSystemService::isFullScreen() const
    {
        @autoreleasepool
        {
            // Get the application's main window using native macOS API
            NSApplication* app = [NSApplication sharedApplication];
            NSWindow* mainWindow = [app mainWindow];
            
            if (mainWindow == nil)
            {
                // If no main window, try to get the key window
                mainWindow = [app keyWindow];
            }
            
            if (mainWindow == nil)
            {
                return false;
            }

            // Check if window is in fullscreen mode
            return ([mainWindow styleMask] & NSWindowStyleMaskFullScreen) != 0;
        }
    }

    void MacSystemService::requestUserAttention(bool critical) const
    {
        @autoreleasepool
        {
            NSApplication* app = [NSApplication sharedApplication];
            if (!app)
            {
                return;
            }
            NSApplicationActivationPolicy policy = [app activationPolicy];
            if (policy == NSApplicationActivationPolicyProhibited)
            {
                return;
            }
            NSRequestUserAttentionType type = critical ? NSCriticalRequest : NSInformationalRequest;
            [app requestUserAttention:type];
        }
    }
}

#endif
