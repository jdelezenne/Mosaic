set(target MosaicCore)

if(WIN32)
    set(platform_libraries
        shell32
        shlwapi
        comctl32
        mpr # WNetGetConnectionW
    )

    set(platform_sources
        Sources/Mosaic/Core/Platform/Windows/SystemService.cpp
        Sources/Mosaic/Core/Platform/Windows/SystemService.hpp
        Sources/Mosaic/Core/Platform/Windows/SystemInformation.cpp
        Sources/Mosaic/Core/Platform/Windows/SystemInformation.hpp
        
        Sources/Mosaic/Core/Platform/Windows/AudioService.cpp
        Sources/Mosaic/Core/Platform/Windows/SharedLibrary.cpp
        Sources/Mosaic/Core/Platform/Windows/SharedLibrary.hpp
    )

elseif(APPLE)
    set(platform_libraries
        "-framework Cocoa"
        "-framework AppKit"
        "-framework CoreFoundation"
        "-framework CoreServices"
        "-framework AVFoundation"
        "-framework AudioToolbox"
        "-framework QuartzCore"
        "-framework UniformTypeIdentifiers"
        "-framework IOKit"
        "-framework Security"
        resolv
    )

    set(platform_sources
        Sources/Mosaic/Core/Platform/Mac/SystemService.mm
        Sources/Mosaic/Core/Platform/Mac/SystemService.hpp
        Sources/Mosaic/Core/Platform/Mac/SystemInformation.mm
        Sources/Mosaic/Core/Platform/Mac/SystemInformation.hpp
        Sources/Mosaic/Storage/Platform/Mac/FileSystem.mm
        Sources/Mosaic/Core/Platform/Mac/AudioService.mm
        Sources/Mosaic/Core/Platform/Mac/SharedLibrary.cpp
        Sources/Mosaic/Core/Platform/Mac/SharedLibrary.hpp
    )
endif()

set(sources
    Sources/Mosaic/Core/String.cpp
    Sources/Mosaic/Core/String.hpp
    Sources/Mosaic/Core/StringView.hpp
    Sources/Mosaic/Core/Vector.hpp
    Sources/Mosaic/Core/Deque.hpp
    Sources/Mosaic/Core/Queue.hpp
    Sources/Mosaic/Core/Result.hpp
    Sources/Mosaic/Core/HashSet.hpp
    Sources/Mosaic/Core/HashMap.hpp

    Sources/Mosaic/Core/Assert.hpp
    Sources/Mosaic/Core/AssertHandler.cpp
    Sources/Mosaic/Core/AssertHandler.hpp
    Sources/Mosaic/Core/InputUtilities.cpp
    Sources/Mosaic/Core/InputUtilities.hpp
    Sources/Mosaic/Core/StringUtilities.cpp
    Sources/Mosaic/Core/StringUtilities.hpp
    Sources/Mosaic/Core/StringReader.cpp
    Sources/Mosaic/Core/StringReader.hpp
    Sources/Mosaic/Core/DirectoryUtilities.cpp
    Sources/Mosaic/Core/DirectoryUtilities.hpp
    Sources/Mosaic/Core/AccentColor.cpp
    Sources/Mosaic/Core/AccentColor.hpp
    Sources/Mosaic/Core/Color.hpp
    Sources/Mosaic/Core/ColorConstants.cpp
    Sources/Mosaic/Core/ColorConstants.hpp
    Sources/Mosaic/Core/ColorConversion.cpp
    Sources/Mosaic/Core/ColorConversion.hpp
    Sources/Mosaic/Core/ColorNames.cpp
    Sources/Mosaic/Core/ColorNames.hpp
    Sources/Mosaic/Core/SystemInformation.cpp
    Sources/Mosaic/Core/SystemInformation.hpp
    Sources/Mosaic/Core/LocaleUtilities.cpp
    Sources/Mosaic/Core/Logging.cpp
    Sources/Mosaic/Core/Logging.hpp
    Sources/Mosaic/Core/LogTarget.hpp
    Sources/Mosaic/Core/ConsoleLogTarget.cpp
    Sources/Mosaic/Core/ConsoleLogTarget.hpp
    Sources/Mosaic/Core/FileLogTarget.hpp
    Sources/Mosaic/Core/LogServiceTarget.hpp
    Sources/Mosaic/Core/AssertHandler.cpp
    Sources/Mosaic/Core/AssertHandler.hpp
    Sources/Mosaic/Core/TypeInfo/TypeId.hpp
    Sources/Mosaic/Core/TypeInfo/TypeName.hpp
    Sources/Mosaic/Core/TypeInfo/TypeTraits.hpp
    Sources/Mosaic/Core/TypeInfo/AttributeDescriptor.hpp
    Sources/Mosaic/Core/TypeInfo/FieldDescriptor.hpp
    Sources/Mosaic/Core/TypeInfo/PropertyDescriptor.hpp
    Sources/Mosaic/Core/TypeInfo/TypeDescriptor.hpp
    Sources/Mosaic/Core/TypeInfo/TypeRegistry.hpp
    Sources/Mosaic/Core/TypeInfo/TypeRegistry.cpp
    Sources/Mosaic/Core/TypeInfo/TypeRegistration.hpp
    Sources/Mosaic/Core/TypeInfo/TypeMacros.hpp
    Sources/Mosaic/Core/TypeInfo/AttributeMacros.hpp
    
    Sources/Mosaic/Core/TypeInfo/BuiltinTypes.cpp
    Sources/Mosaic/Core/TypeInfo/TypeInfo.hpp
    Sources/Mosaic/Core/Common.hpp
    Sources/Mosaic/Core/Platform/SharedLibrary.hpp

    Sources/Mosaic/Platform/SystemService.cpp
    Sources/Mosaic/Platform/SystemService.hpp
    Sources/Mosaic/Platform/AudioService.hpp

    Sources/Mosaic/Services/LogService.cpp
    Sources/Mosaic/Services/LogService.hpp
    Sources/Mosaic/Services/MarketplaceService.cpp
    Sources/Mosaic/Services/MarketplaceService.hpp
    Sources/Mosaic/Services/NavigationService.cpp
    Sources/Mosaic/Services/NavigationService.hpp
    Sources/Mosaic/Services/NotificationService.cpp
    Sources/Mosaic/Services/NotificationService.hpp
    Sources/Mosaic/Services/ConsoleService.cpp
    Sources/Mosaic/Services/ConsoleService.hpp
    Sources/Mosaic/Services/SelectionService.cpp
    Sources/Mosaic/Services/SelectionService.hpp
    Sources/Mosaic/Services/HistoryService.cpp
    Sources/Mosaic/Services/HistoryService.hpp
    Sources/Mosaic/Services/ServiceContainer.cpp
    Sources/Mosaic/Services/ServiceContainer.hpp
    Sources/Mosaic/Services/SettingsService.cpp
    Sources/Mosaic/Services/SettingsService.hpp
    Sources/Mosaic/Services/SettingsPath.cpp
    Sources/Mosaic/Services/SettingsPath.hpp
    Sources/Mosaic/Services/Service.hpp

    Sources/Mosaic/Commands/CommandArguments.cpp
    Sources/Mosaic/Commands/CommandArguments.hpp
    Sources/Mosaic/Commands/CommandRegistry.cpp
    Sources/Mosaic/Commands/CommandRegistry.hpp
    Sources/Mosaic/Commands/CommandService.cpp
    Sources/Mosaic/Commands/CommandService.hpp

    Sources/Mosaic/Extensions/Extension.hpp
    Sources/Mosaic/Extensions/Extension.cpp
    Sources/Mosaic/Extensions/ExtensionService.cpp
    Sources/Mosaic/Extensions/ExtensionService.hpp
    Sources/Mosaic/Extensions/CategoryOrder.cpp
    Sources/Mosaic/Extensions/CategoryOrder.hpp
    Sources/Mosaic/Extensions/Module.cpp
    Sources/Mosaic/Extensions/Module.hpp

    Sources/Mosaic/Providers/Provider.hpp
    Sources/Mosaic/Providers/Provider.cpp
    Sources/Mosaic/Providers/CommandProvider.cpp
    Sources/Mosaic/Providers/CommandProvider.hpp
    Sources/Mosaic/Providers/FileProvider.cpp
    Sources/Mosaic/Providers/FileProvider.hpp
    Sources/Mosaic/Providers/FileSystemProvider.cpp
    Sources/Mosaic/Providers/FileSystemProvider.hpp
    Sources/Mosaic/Providers/SettingsProvider.cpp
    Sources/Mosaic/Providers/SettingsProvider.hpp
    Sources/Mosaic/Providers/ViewProvider.hpp
    Sources/Mosaic/Providers/ViewCapability.hpp
    Sources/Mosaic/Providers/ProviderService.hpp
    Sources/Mosaic/Providers/ProviderService.cpp
    Sources/Mosaic/Providers/DataProvider.hpp

    Sources/Mosaic/Data/DataType.hpp
    Sources/Mosaic/Data/FileExtension.hpp
    Sources/Mosaic/Data/DataHandle.hpp
    Sources/Mosaic/Data/DataSource.hpp
    Sources/Mosaic/Data/DataErrors.cpp
    Sources/Mosaic/Data/Decoder.hpp
    Sources/Mosaic/Data/VideoDecoder.hpp
    Sources/Mosaic/Data/Encoder.hpp
    Sources/Mosaic/Data/EncodingOptions.cpp
    Sources/Mosaic/Data/EncodingOptions.hpp
    Sources/Mosaic/Data/DataService.hpp
    Sources/Mosaic/Data/DataService.cpp

    Sources/Mosaic/Storage/FileEntry.hpp
    Sources/Mosaic/Storage/VolumeInfo.hpp
    Sources/Mosaic/Storage/FileSystem.hpp
    Sources/Mosaic/Storage/Platform/FileSystem.hpp
    Sources/Mosaic/Storage/Platform/PlatformFileSystem.hpp
    Sources/Mosaic/Storage/FileService.cpp
    Sources/Mosaic/Storage/FileService.hpp
    Sources/Mosaic/Storage/FileUtilities.cpp
    Sources/Mosaic/Storage/FileUtilities.hpp
    Sources/Mosaic/Storage/Path.cpp
    Sources/Mosaic/Storage/Path.hpp
    Sources/Mosaic/Storage/TextUtilities.cpp
    Sources/Mosaic/Storage/TextUtilities.hpp

    Sources/Mosaic/Storage/Stream.hpp
    Sources/Mosaic/Storage/MemoryStream.hpp
    Sources/Mosaic/Storage/SubStream.hpp
    Sources/Mosaic/Storage/PathUtilities.hpp
    Sources/Mosaic/Storage/FileStream.cpp
    Sources/Mosaic/Storage/FileStream.hpp
    Sources/Mosaic/Storage/DeflateDecompressStream.cpp
    Sources/Mosaic/Storage/DeflateDecompressStream.hpp

    Sources/Mosaic/Network/HttpClient.cpp
    Sources/Mosaic/Network/HttpClient.hpp
    Sources/Mosaic/Network/Url.cpp
    Sources/Mosaic/Network/Url.hpp
    Sources/Mosaic/Network/TcpSocket.cpp
    Sources/Mosaic/Network/TcpSocket.hpp
    Sources/Mosaic/Network/SmtpClient.cpp
    Sources/Mosaic/Network/SmtpClient.hpp
    Sources/Mosaic/Network/DnsClient.cpp
    Sources/Mosaic/Network/DnsClient.hpp
    Sources/Mosaic/Network/TlsSocket.cpp
    Sources/Mosaic/Network/TlsSocket.hpp

    Sources/Mosaic/Cryptography/SHA1.cpp
    Sources/Mosaic/Cryptography/SHA1.hpp
    Sources/Mosaic/Cryptography/MD5.cpp
    Sources/Mosaic/Cryptography/MD5.hpp
    Sources/Mosaic/Cryptography/Crc32.cpp
    Sources/Mosaic/Cryptography/Crc32.hpp

    Sources/Mosaic/Core/UUID.cpp
    Sources/Mosaic/Core/UUID.hpp
    Sources/Mosaic/Core/TimeUtilities.cpp
    Sources/Mosaic/Core/TimeUtilities.hpp
    Sources/Mosaic/Core/Base64.cpp
    Sources/Mosaic/Core/Base64.hpp

    Sources/Mosaic/Graphics/ImageConversions.cpp
    Sources/Mosaic/Graphics/ImageConversions.hpp

    Sources/Mosaic/Builtins/Data/Text.hpp
    Sources/Mosaic/Builtins/Decoders/BinaryDecoder.hpp
    Sources/Mosaic/Builtins/Decoders/BinaryDecoder.cpp
    Sources/Mosaic/Builtins/Decoders/TextBufferCache.hpp
    Sources/Mosaic/Builtins/Decoders/TextBufferCache.cpp
    Sources/Mosaic/Builtins/Decoders/TextDecoder.hpp
    Sources/Mosaic/Builtins/Decoders/TextDecoder.cpp
    Sources/Mosaic/Builtins/Encoders/TextEncoder.hpp
    Sources/Mosaic/Builtins/Data/Archive.hpp
    Sources/Mosaic/Builtins/Data/Audio.hpp
    Sources/Mosaic/Builtins/Data/Audio.cpp
    Sources/Mosaic/Builtins/Data/Image.hpp
    Sources/Mosaic/Builtins/Data/Image.cpp
    Sources/Mosaic/Builtins/Data/Palette.hpp
    Sources/Mosaic/Builtins/Data/Palette.cpp
    Sources/Mosaic/Builtins/Data/StandardPalettes.hpp
    Sources/Mosaic/Builtins/Data/StandardPalettes.cpp
    Sources/Mosaic/Builtins/Data/DiskImage.hpp

    Sources/Mosaic/Compression/Deflate.cpp
    Sources/Mosaic/Compression/Deflate.hpp
    Sources/Mosaic/Compression/Bzip2.cpp
    Sources/Mosaic/Compression/Bzip2.hpp
    Sources/Mosaic/Compression/Gzip.cpp
    Sources/Mosaic/Compression/Gzip.hpp
    Sources/Mosaic/Compression/Xz.cpp
    Sources/Mosaic/Compression/Xz.hpp
    Sources/Mosaic/Compression/Lzma.cpp
    Sources/Mosaic/Compression/Lzma.hpp
    Sources/Mosaic/Compression/Ppmd.cpp
    Sources/Mosaic/Compression/Ppmd.hpp

    Sources/Mosaic/Data/DiskImageDecoder.hpp

    Sources/Mosaic/Core/CoreModule.cpp
    Sources/Mosaic/Core/CoreModule.hpp
    Sources/Mosaic/Core/Commands/Commands.hpp
    Sources/Mosaic/Core/Commands/ConsoleCommands.cpp
    Sources/Mosaic/Core/Commands/HistoryCommands.cpp
    Sources/Mosaic/Core/Commands/TypeCommands.cpp
    Sources/Mosaic/Core/Commands/ImageCommands.cpp
    Sources/Mosaic/Core/Commands/TextCommands.cpp
    Sources/Mosaic/Core/Commands/ExtensionCommands.cpp
    Sources/Mosaic/Core/Commands/ArchiveCommands.cpp
    Sources/Mosaic/Core/Commands/DataCommands.cpp
    Sources/Mosaic/Core/TypeInfo/PropertyPath.hpp
    Sources/Mosaic/Core/TypeInfo/PropertyPath.cpp
    Sources/Mosaic/Services/ConsoleWriter.hpp
    Sources/Mosaic/Services/ConsoleWriter.cpp

    Sources/Mosaic/Data/Serializer.cpp
    Sources/Mosaic/Data/Serializer.hpp
)

add_library(
    ${target}
    SHARED
        ${sources}
        ${platform_sources}
)

mosaic_setup_target(${target})

target_include_directories(
    ${target}
    PUBLIC
    "Sources"
)

target_link_libraries(
    ${target}
    PUBLIC
        ${platform_libraries}
        nlohmann_json::nlohmann_json
        CURL::libcurl
        stb
)

find_library(ZLIB_LIBRARY NAMES z zlib)
if(ZLIB_LIBRARY)
    target_link_libraries(${target} PUBLIC ${ZLIB_LIBRARY})
endif()

find_library(BZ2_LIBRARY NAMES bz2)
if(BZ2_LIBRARY)
    target_link_libraries(${target} PUBLIC ${BZ2_LIBRARY})
endif()

find_library(LZMA_LIBRARY NAMES lzma)
if(LZMA_LIBRARY)
    target_link_libraries(${target} PUBLIC ${LZMA_LIBRARY})
endif()

set_target_properties(
    ${target}
    PROPERTIES
    FOLDER "Mosaic/Libraries"
)
