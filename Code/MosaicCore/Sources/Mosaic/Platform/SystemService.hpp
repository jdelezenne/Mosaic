#pragma once

#include "Mosaic/Core/Color.hpp"
#include "Mosaic/Core/Core.hpp"
#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"

namespace Mosaic
{
    enum class SystemIconType
    {
        Computer,
        Drive,
        Directory,
        File,
        Process,
        Home,
        Desktop,
        Documents,
        Downloads,
        Pictures,
        Music,
        Movies,
    };

    enum class SystemIconSize
    {
        Small,
        Medium,
        Large,
        ExtraLarge,
    };

    struct SystemIconInfo final
    {
        void* handle = nullptr;
        SystemIconType type = SystemIconType::File;
        SystemIconSize size = SystemIconSize::Small;
    };

    class SystemService
    {
    public:
        virtual ~SystemService() = default;

        struct AppInfo final
        {
            String id;              // bundle identifier on macOS, exe path on Windows
            String name;            // localized app name or executable name
            Vector<uint8> iconPng;  // optional PNG-encoded icon
        };

        // System information
        virtual String getComputerName() const = 0;
        virtual String getUserName() const = 0;
        virtual String getSystemDirectory() const = 0;
        virtual String getTempDirectory() const = 0;
        virtual String getExecutableDirectory() const = 0;
        virtual Vector<String> getEnvironmentVariables() const = 0;
        virtual String getEnvironmentVariable(String const& name) const = 0;

        // Clipboard operations
        virtual bool copyToClipboard(String const& text) const = 0;
        virtual String getClipboardText() const = 0;
        virtual bool copyFilesToClipboard(Vector<String> const& filePaths) const = 0;
        virtual bool copyImageToClipboard(Vector<uint8> const& pngBytes) const = 0;
        virtual bool hasClipboardFiles() const = 0;
        virtual Vector<String> getClipboardFiles() const = 0;
        virtual bool hasClipboardImage() const = 0;
        virtual Vector<uint8> getClipboardImagePNG() const = 0;
        virtual uint64_t getClipboardSequenceNumber() const = 0;
        // Custom self-marker support to disambiguate programmatic copies from external ones
        // Implementations should store the marker alongside clipboard contents without clearing them
        virtual bool setClipboardSelfMarker(String const& id) const = 0;
        virtual String getClipboardSelfMarker() const = 0;
        // Best-effort clipboard source application (heuristic on macOS)
        virtual AppInfo getLikelyClipboardSourceApp() const = 0;

        // Process management
        virtual bool openFile(String const& filePath) const = 0;
        virtual bool openFileWith(String const& filePath, String const& applicationPath) const = 0;
        virtual bool openFileAtLine(String const& filePath, int lineNumber) const = 0;
        virtual bool executeCommand(String const& command, Vector<String> const& arguments = {}) const = 0;

        // Open a URL with the system default handler (e.g., browser)
        virtual bool openUrl(String const& url) const = 0;

        virtual bool openDirectory(String const& directoryPath) const = 0;
        virtual bool showInFileExplorer(String const& filePath) const = 0;
        virtual bool showFileProperties(String const& filePath) const = 0;
        virtual bool openTerminalAt(String const& directoryPath) const = 0;
        virtual bool quitProcess(int pid) const = 0;
        virtual bool forceQuitProcess(int pid) const = 0;

        // File type information
        virtual String getFileTypeDescription(String const& filePath) const = 0;
        virtual String getFileTypeDescriptionByExtension(String const& extension) const = 0;
        virtual Vector<String> getAssociatedApplications(String const& filePath) const = 0;
        virtual String getDefaultApplication(String const& filePath) const = 0;

        // Icon management
        virtual SystemIconInfo getSystemIcon(SystemIconType type, SystemIconSize size = SystemIconSize::Small) const = 0;
        virtual SystemIconInfo getIconByPath(String const& filePath, SystemIconSize size = SystemIconSize::Small) const = 0;
        virtual SystemIconInfo getIconByExtension(String const& extension, SystemIconSize size = SystemIconSize::Small) const = 0;
        virtual void releaseIcon(SystemIconInfo const& iconInfo) = 0;

        // File operations
        virtual bool moveToTrash(String const& filePath) const = 0;

        // System dialogs
        virtual String showOpenFileDialog(
            String const& title = "",
            String const& defaultPath = "",
            Vector<std::pair<String, String>> const& filters = {}) const = 0;

        virtual String showSaveFileDialog(
            String const& title = "",
            String const& defaultPath = "",
            Vector<std::pair<String, String>> const& filters = {}) const = 0;

        virtual String showSelectDirectoryDialog(
            String const& title = "",
            String const& defaultPath = "") const = 0;

        enum class KnownFolder
        {
            Desktop,
            Documents,
            Downloads,
            Pictures,
            Music,
            VideosOrMovies,
            Home,
        };

        // Returns empty string if not available on the platform
        virtual String getKnownFolderPath(KnownFolder folder) const = 0;

        // Return platform-appropriate application data directory for app
        virtual String getAppDataDirectory(String const& appName) const = 0;

        // Resource path resolution
        virtual String getContentDirectory() const = 0;
        virtual String getResourcePath(String const& relativePath) const = 0;
        virtual String getExtensionsDirectory() const = 0;

        // Path resolution/normalization
        // Expands user shorthands and returns a canonical absolute path when possible.
        // Returns input unchanged if it cannot be resolved.
        virtual String resolvePath(String const& inputPath) const = 0;

        // System appearance
        virtual Color getSystemAccentColor() const = 0;

        enum class ColorScheme
        {
            Unknown,
            Light,
            Dark,
        };

        virtual ColorScheme getSystemColorScheme() const = 0;
        virtual bool isSystemHighContrastEnabled() const = 0;

        // Window management
        virtual bool toggleFullScreen() = 0;
        virtual bool enterFullScreen() = 0;
        virtual bool exitFullScreen() = 0;
        virtual bool isFullScreen() const = 0;

        // Attention request
        virtual void requestUserAttention(bool critical = false) const = 0;

        // Factory method
        static std::unique_ptr<SystemService> make();

    protected:
        SystemService() = default;
    };
}
