#pragma once

#if defined(MOSAIC_PLATFORM_WINDOWS)

#include "Mosaic/Core/Platform/Windows/Platform.hpp"
#include "Mosaic/Platform/SystemService.hpp"

#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>

namespace Mosaic
{
    class WindowsSystemService final : public SystemService
    {
    private:
        HIMAGELIST systemImageListSmall = NULL;
        HIMAGELIST systemImageListMedium = NULL;
        HIMAGELIST systemImageListLarge = NULL;
        HIMAGELIST systemImageListExtraLarge = NULL;
        void* mainWindowHandle = nullptr;

    public:
        WindowsSystemService();
        ~WindowsSystemService() override;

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

        // Process management
        bool openFile(String const& filePath) const override;
        bool openFileWith(String const& filePath, String const& applicationPath) const override;
        bool openFileAtLine(String const& filePath, int lineNumber) const override;
        bool executeCommand(String const& command, Vector<String> const& arguments = {}) const override;
        bool openUrl(String const& url) const override;
        bool openDirectory(String const& directoryPath) const override;
        bool showInFileExplorer(String const& filePath) const override;
        bool showFileProperties(String const& filePath) const override;
        bool openTerminalAt(String const& directoryPath) const override;
        bool quitProcess(int pid) const override;
        bool forceQuitProcess(int pid) const override;

        // File operations
        bool moveToTrash(String const& filePath) const override;

        // System dialogs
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

        // System appearance
        Color getSystemAccentColor() const override;
        ColorScheme getSystemColorScheme() const override;
        bool isSystemHighContrastEnabled() const override;

        // Window management
        bool toggleFullScreen() override;
        bool enterFullScreen() override;
        bool exitFullScreen() override;
        bool isFullScreen() const override;

        // Window handle management (for fullscreen functionality)
        void setMainWindowHandle(void* hwnd);
        void* getMainWindowHandle() const;

        // Attention request
        void requestUserAttention(bool critical = false) const override;

    private:
        // Helper methods
        std::wstring stringToWideString(String const& str) const;
        String wideStringToString(std::wstring const& wstr) const;

        HICON extractIconFromFile(String const& path, SystemIconSize size) const;
        HICON extractIconFromExtension(String const& extension, SystemIconSize size) const;
        HICON getSystemIconHandle(String const& iconName, SystemIconSize size) const;

        DWORD iconSizeToShil(SystemIconSize size) const;
        int iconSizeToPixels(SystemIconSize size) const;
        HIMAGELIST getImageListForSize(SystemIconSize size) const;

        void initializeSystemImageLists();
        void finalizeSystemImageLists();

        // URL open helper
        bool openUrlImpl(String const& url) const;

        // Registry operations
        String readRegistryString(HKEY rootKey, String const& subKey, String const& valueName) const;
        Vector<String> readRegistrySubKeys(HKEY rootKey, String const& subKey) const;

        // Dialog helpers
        String buildFilterString(Vector<std::pair<String, String>> const& filters) const;
        std::wstring buildFilterStringW(Vector<std::pair<String, String>> const& filters) const;

        // Helpers for known folders
        String knownFolderFromFOLDERID(REFKNOWNFOLDERID rfid) const;

        // Window state tracking for fullscreen toggle
        mutable bool isInFullScreenMode = false;
        mutable WINDOWPLACEMENT savedWindowPlacement = {sizeof(WINDOWPLACEMENT)};
        mutable DWORD savedWindowStyle = 0;
    };
}

#endif
