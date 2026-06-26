#pragma once

#ifdef __APPLE__

#include "Mosaic/Platform/SystemService.hpp"

namespace Mosaic
{
    class MacSystemService final : public SystemService
    {
    private:
    public:
        MacSystemService();
        ~MacSystemService() override;

        // Icon management (new API)
        SystemIconInfo getSystemIcon(SystemIconType type, SystemIconSize size = SystemIconSize::Small) const override;
        SystemIconInfo getIconByPath(String const& filePath, SystemIconSize size = SystemIconSize::Small) const override;
        SystemIconInfo getIconByExtension(String const& extension, SystemIconSize size = SystemIconSize::Small) const override;
        void releaseIcon(SystemIconInfo const& iconInfo) override;

        // File type information
        String getFileTypeDescription(String const& filePath) const override;
        String getFileTypeDescriptionByExtension(String const& extension) const override;
        Vector<String> getAssociatedApplications(String const& filePath) const override;
        String getDefaultApplication(String const& filePath) const override;

        // System information
        String getComputerName() const override;
        String getUserName() const override;
        String getSystemDirectory() const override;
        String getTempDirectory() const override;
        String getExecutableDirectory() const override;
        Vector<String> getEnvironmentVariables() const override;
        String getEnvironmentVariable(String const& name) const override;

        // Clipboard operations
        bool copyToClipboard(String const& text) const override;
        String getClipboardText() const override;
        bool copyFilesToClipboard(Vector<String> const& filePaths) const override;
        bool copyImageToClipboard(Vector<uint8> const& pngBytes) const override;
        bool hasClipboardFiles() const override;
        Vector<String> getClipboardFiles() const override;
        uint64_t getClipboardSequenceNumber() const override;
        bool hasClipboardImage() const override;
        Vector<uint8> getClipboardImagePNG() const override;
        AppInfo getLikelyClipboardSourceApp() const override;
        bool setClipboardSelfMarker(String const& id) const override;
        String getClipboardSelfMarker() const override;

        // File operations
        bool openFile(String const& filePath) const override;
        bool openFileWith(String const& filePath, String const& applicationPath) const override;
        bool openFileAtLine(String const& filePath, int lineNumber) const override;
        bool executeCommand(String const& command, Vector<String> const& arguments = {}) const override;
        bool openUrl(String const& url) const override;
        bool openDirectory(String const& directoryPath) const override;
        bool showInFileExplorer(String const& filePath) const override;
        bool showFileProperties(String const& filePath) const override;
        bool openTerminalAt(String const& directoryPath) const override;
        bool moveToTrash(String const& filePath) const override;
        bool quitProcess(int pid) const override;
        bool forceQuitProcess(int pid) const override;

        String showOpenFileDialog(
            String const& title = "",
            String const& defaultPath = "",
            Vector<std::pair<String, String>> const& filters = {}) const override;
        String showSaveFileDialog(
            String const& title = "",
            String const& defaultPath = "",
            Vector<std::pair<String, String>> const& filters = {}) const override;
        String showSelectDirectoryDialog(
            String const& title = "",
            String const& defaultPath = "") const override;

        // Known folders and app settings
        String getKnownFolderPath(KnownFolder folder) const override;
        String getAppDataDirectory(String const& appName) const override;

        // Resource path resolution
        String getContentDirectory() const override;
        String getResourcePath(String const& relativePath) const override;
        String getExtensionsDirectory() const override;

        // Path resolution
        String resolvePath(String const& inputPath) const override;

        // System appearance
        Color getSystemAccentColor() const override;
        ColorScheme getSystemColorScheme() const override;
        bool isSystemHighContrastEnabled() const override;

        // Window management
        bool toggleFullScreen() override;
        bool enterFullScreen() override;
        bool exitFullScreen() override;
        bool isFullScreen() const override;

        // Attention request
        void requestUserAttention(bool critical = false) const override;

    private:
        void* extractIconFromFile(String const& filePath, SystemIconSize size) const;
        void* extractIconFromExtension(String const& extension, SystemIconSize size) const;
        void* getSystemIconHandle(String const& iconName, SystemIconSize size) const;

        // Objective-C helper methods (implemented in .mm file)
        void* getFileIconImpl(String const& filePath, SystemIconSize size) const;
        void* getDirectoryIconImpl(SystemIconSize size) const;
        void* getVolumeIconImpl(String const& volumePath, SystemIconSize size) const;

        String getFileTypeDescriptionImpl(String const& filePath) const;
        Vector<String> getAssociatedApplicationsImpl(String const& filePath) const;
        String getDefaultApplicationImpl(String const& filePath) const;

        bool openFileImpl(String const& filePath) const;
        bool openFileWithImpl(String const& filePath, String const& applicationPath) const;
        bool openFileAtLineImpl(String const& filePath, int lineNumber) const;
        bool executeCommandImpl(String const& command, Vector<String> const& arguments) const;
        bool openUrlImpl(String const& url) const;
        bool openDirectoryImpl(String const& directoryPath) const;
        bool showInFinderImpl(String const& filePath) const;
        bool openTerminalAtImpl(String const& directoryPath) const;
        bool quitProcessImpl(int pid) const;
        bool forceQuitProcessImpl(int pid) const;

        String showOpenFileDialogImpl(
            String const& title,
            String const& defaultPath,
            Vector<std::pair<String, String>> const& filters) const;

        String showSaveFileDialogImpl(
            String const& title,
            String const& defaultPath,
            Vector<std::pair<String, String>> const& filters) const;

        String showDirectoryDialogImpl(
            String const& title,
            String const& defaultPath) const;
    };
}

#endif
