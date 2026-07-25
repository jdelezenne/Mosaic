#if defined(MOSAIC_PLATFORM_WINDOWS)

#include "Mosaic/Core/Platform/Windows/SystemService.hpp"

#include <algorithm>
#include <iostream>
#include <sstream>

#include <comdef.h>
#include <commoncontrols.h>
#include <dwmapi.h>
#include <knownfolders.h>
#include <lmcons.h>
#include <shellapi.h>
#include <shlwapi.h>

namespace Mosaic
{
    WindowsSystemService::WindowsSystemService()
    {
        initializeSystemImageLists();
    }

    WindowsSystemService::~WindowsSystemService()
    {
        finalizeSystemImageLists();
    }

    SystemIconInfo WindowsSystemService::getIconByPath(String const& filePath, SystemIconSize size) const
    {
        SystemIconInfo info;
        info.size = size;
        info.type = SystemIconType::File;

        HICON const icon = extractIconFromFile(filePath, size);
        if (icon != NULL)
        {
            info.handle = icon;
        }

        return info;
    }

    SystemIconInfo WindowsSystemService::getIconByExtension(String const& extension, SystemIconSize size) const
    {
        SystemIconInfo info;
        info.size = size;
        info.type = SystemIconType::File;

        HICON const icon = extractIconFromExtension(extension, size);
        if (icon != NULL)
        {
            info.handle = icon;
        }

        return info;
    }

    SystemIconInfo WindowsSystemService::getSystemIcon(SystemIconType type, SystemIconSize size) const
    {
        SystemIconInfo info;
        info.size = size;
        info.type = type;

        HICON icon = NULL;
        switch (type)
        {
            case SystemIconType::Directory:
                icon = getSystemIconHandle("folder", size);
                break;
            case SystemIconType::Drive:
            {
                String const drivePath = "C:\\";
                icon = extractIconFromFile(drivePath, size);
                break;
            }
            case SystemIconType::Computer:
                icon = getSystemIconHandle("computer", size);
                break;
            case SystemIconType::File:
            default:
                // No specific system icon, leave null
                break;
        }

        if (icon != NULL)
        {
            info.handle = icon;
        }

        return info;
    }

    void WindowsSystemService::releaseIcon(SystemIconInfo const& iconInfo)
    {
        if (iconInfo.handle != NULL)
        {
            DestroyIcon(static_cast<HICON>(iconInfo.handle));
        }
    }

    String WindowsSystemService::getFileTypeDescription(String const& filePath) const
    {
        std::wstring const wFilePath = stringToWideString(filePath);

        SHFILEINFOW sfi = {};
        if (SHGetFileInfoW(wFilePath, 0, &sfi, sizeof(sfi), SHGFI_TYPENAME))
        {
            return wideStringToString(sfi.szTypeName);
        }

        return "";
    }

    String WindowsSystemService::getFileTypeDescriptionByExtension(String const& extension) const
    {
        String const tempFileName = "temp." + extension;
        std::wstring const wTempFileName = stringToWideString(tempFileName);

        SHFILEINFOW sfi = {};
        if (SHGetFileInfoW(wTempFileName, FILE_ATTRIBUTE_NORMAL, &sfi, sizeof(sfi), SHGFI_TYPENAME | SHGFI_USEFILEATTRIBUTES))
        {
            return wideStringToString(sfi.szTypeName);
        }

        return "";
    }

    Vector<String> WindowsSystemService::getAssociatedApplications(String const& filePath) const
    {
        Vector<String> applications;

        // Get file extension
        String extension = filePath;
        usize const dotPos = extension.find_last_of('.');
        if (dotPos != String::InvalidIndex)
        {
            extension = extension.substring(dotPos);
        }

        // Query registry for associated applications
        String const keyPath = "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\FileExts\\" + extension + "\\OpenWithList";
        Vector<String> const appKeys = readRegistrySubKeys(HKEY_CURRENT_USER, keyPath);

        for (String const& appKey : appKeys)
        {
            if (!appKey.isEmpty() && appKey != "MRUList")
            {
                applications.append(appKey);
            }
        }

        return applications;
    }

    String WindowsSystemService::getDefaultApplication(String const& filePath) const
    {
        std::wstring const wFilePath = stringToWideString(filePath);

        wchar_t buffer[MAX_PATH] = {0};
        DWORD bufferSize = MAX_PATH;

        if (AssocQueryStringW(ASSOCF_NONE, ASSOCSTR_EXECUTABLE, wFilePath, L"open", buffer, &bufferSize) == S_OK)
        {
            return wideStringToString(buffer);
        }

        return "";
    }

    String WindowsSystemService::getComputerName() const
    {
        wchar_t buffer[MAX_COMPUTERNAME_LENGTH + 1];
        DWORD size = sizeof(buffer) / sizeof(buffer[0]);

        if (GetComputerNameW(buffer, &size))
        {
            return wideStringToString(buffer);
        }

        return "";
    }

    String WindowsSystemService::getUserName() const
    {
        wchar_t buffer[UNLEN + 1];
        DWORD size = sizeof(buffer) / sizeof(buffer[0]);

        if (GetUserNameW(buffer, &size))
        {
            return wideStringToString(buffer);
        }

        return "";
    }

    String WindowsSystemService::getSystemDirectory() const
    {
        wchar_t buffer[MAX_PATH];
        UINT const length = GetSystemDirectoryW(buffer, MAX_PATH);

        if (length > 0)
        {
            return wideStringToString(std::wstring(buffer, length));
        }

        return "";
    }

    String WindowsSystemService::getTempDirectory() const
    {
        wchar_t buffer[MAX_PATH];
        DWORD const length = GetTempPathW(MAX_PATH, buffer);

        if (length > 0)
        {
            return wideStringToString(std::wstring(buffer, length - 1)); // Remove trailing backslash
        }

        return "";
    }

    String WindowsSystemService::getExecutableDirectory() const
    {
        wchar_t buffer[MAX_PATH];
        DWORD const length = GetModuleFileNameW(NULL, buffer, MAX_PATH);

        if (length > 0 && length < MAX_PATH)
        {
            std::wstring executablePath(buffer, length);
            std::filesystem::path const path(executablePath);
            return wideStringToString(path.parent_path().wstring());
        }

        return "";
    }

    Vector<String> WindowsSystemService::getEnvironmentVariables() const
    {
        Vector<String> variables;

        wchar_t* const envStrings = GetEnvironmentStringsW();
        if (envStrings == nullptr)
        {
            return variables;
        }

        wchar_t const* current = envStrings;
        while (*current != L'\0')
        {
            std::wstring const envVar(current);
            variables.append(wideStringToString(envVar));
            current += envVar.getCount() + 1;
        }

        FreeEnvironmentStringsW(envStrings);
        return variables;
    }

    String WindowsSystemService::getEnvironmentVariable(String const& name) const
    {
        std::wstring const wName = stringToWideString(name);

        DWORD const size = GetEnvironmentVariableW(wName, nullptr, 0);
        if (size == 0)
        {
            return "";
        }

        std::wstring value(size - 1, L'\0');
        GetEnvironmentVariableW(wName, value, size);

        return wideStringToString(value);
    }

    bool WindowsSystemService::copyToClipboard(String const& text) const
    {
        if (!OpenClipboard(NULL))
        {
            return false;
        }

        EmptyClipboard();

        std::wstring const wText = stringToWideString(text);
        usize const size = (wText.getCount() + 1) * sizeof(wchar_t);

        HGLOBAL const hMem = GlobalAlloc(GMEM_MOVEABLE, size);
        if (hMem == NULL)
        {
            CloseClipboard();
            return false;
        }

        void* const pMem = GlobalLock(hMem);
        if (pMem == nullptr)
        {
            GlobalFree(hMem);
            CloseClipboard();
            return false;
        }

        std::memcpy(pMem, wText, size);
        GlobalUnlock(hMem);

        SetClipboardData(CF_UNICODETEXT, hMem);
        CloseClipboard();

        return true;
    }

    String WindowsSystemService::getClipboardText() const
    {
        if (!OpenClipboard(NULL))
        {
            return "";
        }

        HANDLE const hData = GetClipboardData(CF_UNICODETEXT);
        if (hData == NULL)
        {
            CloseClipboard();
            return "";
        }

        wchar_t const* const pData = static_cast<wchar_t const*>(GlobalLock(hData));
        if (pData == nullptr)
        {
            CloseClipboard();
            return "";
        }

        String const result = wideStringToString(pData);
        GlobalUnlock(hData);
        CloseClipboard();

        return result;
    }

    bool WindowsSystemService::copyFilesToClipboard(Vector<String> const& filePaths) const
    {
        if (filePaths.isEmpty() || !OpenClipboard(NULL))
        {
            return false;
        }

        EmptyClipboard();

        // Calculate total size needed
        usize totalSize = sizeof(DROPFILES);
        for (String const& path : filePaths)
        {
            std::wstring const wPath = stringToWideString(path);
            totalSize += (wPath.getCount() + 1) * sizeof(wchar_t);
        }
        totalSize += sizeof(wchar_t); // Final null terminator

        HGLOBAL const hMem = GlobalAlloc(GMEM_MOVEABLE, totalSize);
        if (hMem == NULL)
        {
            CloseClipboard();
            return false;
        }

        DROPFILES* const pDropFiles = static_cast<DROPFILES*>(GlobalLock(hMem));
        if (pDropFiles == nullptr)
        {
            GlobalFree(hMem);
            CloseClipboard();
            return false;
        }

        pDropFiles->pFiles = sizeof(DROPFILES);
        pDropFiles->fWide = TRUE;
        pDropFiles->pt.x = 0;
        pDropFiles->pt.y = 0;
        pDropFiles->fNC = FALSE;

        wchar_t* pFileList = reinterpret_cast<wchar_t*>(reinterpret_cast<BYTE*>(pDropFiles) + sizeof(DROPFILES));

        for (String const& path : filePaths)
        {
            std::wstring const wPath = stringToWideString(path);
            wcscpy(pFileList, wPath);
            pFileList += wPath.getCount() + 1;
        }
        *pFileList = L'\0'; // Final terminator

        GlobalUnlock(hMem);
        SetClipboardData(CF_HDROP, hMem);
        CloseClipboard();

        return true;
    }

    bool WindowsSystemService::hasClipboardFiles() const
    {
        if (!OpenClipboard(NULL))
        {
            return false;
        }

        bool const hasFiles = IsClipboardFormatAvailable(CF_HDROP);
        CloseClipboard();

        return hasFiles;
    }

    Vector<String> WindowsSystemService::getClipboardFiles() const
    {
        Vector<String> filePaths;

        if (!OpenClipboard(NULL))
        {
            return filePaths;
        }

        HANDLE const hData = GetClipboardData(CF_HDROP);
        if (hData == NULL)
        {
            CloseClipboard();
            return filePaths;
        }

        HDROP const hDrop = static_cast<HDROP>(GlobalLock(hData));
        if (hDrop == nullptr)
        {
            CloseClipboard();
            return filePaths;
        }

        UINT const fileCount = DragQueryFileW(hDrop, 0xFFFFFFFF, nullptr, 0);
        for (UINT i = 0; i < fileCount; ++i)
        {
            UINT const pathLength = DragQueryFileW(hDrop, i, nullptr, 0);
            if (pathLength > 0)
            {
                std::wstring wPath(pathLength, L'\0');
                DragQueryFileW(hDrop, i, wPath, pathLength + 1);
                filePaths.append(wideStringToString(wPath));
            }
        }

        GlobalUnlock(hData);
        CloseClipboard();

        return filePaths;
    }

    uint64_t WindowsSystemService::getClipboardSequenceNumber() const
    {
        // Use Win32 clipboard sequence number API
        // Returns monotonically increasing value when clipboard changes
        return static_cast<uint64_t>(GetClipboardSequenceNumber());
    }

    bool WindowsSystemService::hasClipboardImage() const
    {
        return IsClipboardFormatAvailable(CF_DIB) ||
               IsClipboardFormatAvailable(CF_DIBV5) ||
               IsClipboardFormatAvailable(CF_BITMAP);
    }

    Vector<uint8> WindowsSystemService::getClipboardImagePNG() const
    {
        Vector<uint8> out;
        if (!OpenClipboard(NULL))
        {
            return out;
        }
        HANDLE hData = GetClipboardData(CF_DIBV5);
        if (!hData)
        {
            hData = GetClipboardData(CF_DIB);
        }

        if (hData)
        {
            void* pData = GlobalLock(hData);
            if (pData)
            {
                // Minimal conversion path skipped here; platform PNG encoding would be required.
                GlobalUnlock(hData);
            }
        }
        CloseClipboard();
        return out;
    }

    bool WindowsSystemService::copyImageToClipboard(Vector<uint8> const& pngBytes) const
    {
        // Minimal: place PNG bytes under a custom registered format so apps that accept PNG on clipboard can read it.
        if (pngBytes.isEmpty())
        {
            return false;
        }
        UINT pngFormat = RegisterClipboardFormatW(L"image/png");
        if (pngFormat == 0)
        {
            return false;
        }

        if (!OpenClipboard(NULL))
        {
            return false;
        }
        EmptyClipboard();

        HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, pngBytes.getCount());
        if (!hMem)
        {
            CloseClipboard();
            return false;
        }
        void* p = GlobalLock(hMem);
        if (!p)
        {
            GlobalFree(hMem);
            CloseClipboard();
            return false;
        }
        std::memcpy(p, pngBytes, pngBytes.getCount());
        GlobalUnlock(hMem);
        SetClipboardData(pngFormat, hMem);
        CloseClipboard();
        return true;
    }

    bool WindowsSystemService::setClipboardSelfMarker(String const& id) const
    {
        if (!OpenClipboard(NULL))
        {
            return false;
        }
        UINT fmt = RegisterClipboardFormatW(L"com.mosaic.selfMarker");
        if (!fmt)
        {
            CloseClipboard();
            return false;
        }
        HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, id.getCount());
        if (!hMem)
        {
            CloseClipboard();
            return false;
        }
        void* p = GlobalLock(hMem);
        if (!p)
        {
            GlobalFree(hMem);
            CloseClipboard();
            return false;
        }
        std::memcpy(p, id, id.getCount());
        GlobalUnlock(hMem);
        SetClipboardData(fmt, hMem);
        CloseClipboard();
        return true;
    }

    String WindowsSystemService::getClipboardSelfMarker() const
    {
        String out;
        if (!OpenClipboard(NULL))
        {
            return out;
        }
        UINT fmt = RegisterClipboardFormatW(L"com.mosaic.selfMarker");
        if (fmt)
        {
            HANDLE h = GetClipboardData(fmt);
            if (h)
            {
                void* p = GlobalLock(h);
                if (p)
                {
                    SIZE_T sz = GlobalSize(h);
                    out.assign(static_cast<char const*>(p), static_cast<char const*>(p) + sz);
                    GlobalUnlock(h);
                }
            }
        }
        CloseClipboard();
        return out;
    }

    SystemService::AppInfo WindowsSystemService::getLikelyClipboardSourceApp() const
    {
        AppInfo info;
        HWND hwndOwner = GetClipboardOwner();
        if (!hwndOwner)
        {
            hwndOwner = GetForegroundWindow();
        }

        if (hwndOwner)
        {
            DWORD pid = 0;
            GetWindowThreadProcessId(hwndOwner, &pid);
            if (pid)
            {
                HANDLE hProcess = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
                if (hProcess)
                {
                    wchar_t path[MAX_PATH];
                    DWORD size = MAX_PATH;

                    if (QueryFullProcessImageNameW(hProcess, 0, path, &size))
                    {
                        info.id = wideStringToString(path);
                        std::filesystem::path p(path);
                        info.name = p.stem().string();
                        // Try to get file icon
                        SHFILEINFOW sfi = {};
                        if (SHGetFileInfoW(path, 0, &sfi, sizeof(sfi), SHGFI_ICON))
                        {
                            HICON hIcon = sfi.hIcon;

                            if (hIcon)
                            {
                                // Convert HICON to PNG omitted; keep empty iconPng for now
                                DestroyIcon(hIcon);
                            }
                        }
                    }
                    CloseHandle(hProcess);
                }
            }
        }
        return info;
    }

    bool WindowsSystemService::openFile(String const& filePath) const
    {
        std::wstring const wFilePath = stringToWideString(filePath);

        HINSTANCE const result = ShellExecuteW(NULL, L"open", wFilePath, nullptr, nullptr, SW_SHOWNORMAL);
        return reinterpret_cast<INT_PTR>(result) > 32;
    }

    bool WindowsSystemService::openFileWith(String const& filePath, String const& applicationPath) const
    {
        std::wstring const wApplicationPath = stringToWideString(applicationPath);
        std::wstring const wFilePath = stringToWideString(filePath);

        HINSTANCE const result = ShellExecuteW(NULL, L"open", wApplicationPath, wFilePath, nullptr, SW_SHOWNORMAL);
        return reinterpret_cast<INT_PTR>(result) > 32;
    }

    bool WindowsSystemService::executeCommand(String const& command, Vector<String> const& arguments) const
    {
        std::wstring wCommand = stringToWideString(command);

        // Build arguments string
        std::wstring wArguments;
        for (usize i = 0; i < arguments.getCount(); ++i)
        {
            if (i > 0)
                wArguments += L" ";

            std::wstring arg = stringToWideString(arguments[i]);
            // Quote arguments that contain spaces
            if (arg.findFirstOf(L' ') != std::wstring::npos)
            {
                wArguments += L"\"" + arg + L"\"";
            }
            else
            {
                wArguments += arg;
            }
        }

        HINSTANCE const result = ShellExecuteW(NULL, L"open", wCommand, wArguments.isEmpty() ? nullptr : wArguments, nullptr, SW_SHOWNORMAL);
        return reinterpret_cast<INT_PTR>(result) > 32;
    }

    bool WindowsSystemService::openUrl(String const& url) const
    {
        return openUrlImpl(url);
    }

    bool WindowsSystemService::openFileAtLine(String const& filePath, int lineNumber) const
    {
        std::wstring wFilePath = stringToWideString(filePath);

        // Get the default application for this file type
        wchar_t defaultApp[MAX_PATH] = {0};
        DWORD defaultAppSize = MAX_PATH;
        HRESULT hr = AssocQueryStringW(ASSOCF_NONE, ASSOCSTR_EXECUTABLE, PathFindExtensionW(wFilePath), nullptr, defaultApp, &defaultAppSize);

        if (SUCCEEDED(hr) && defaultAppSize > 0)
        {
            std::wstring defaultAppPath(defaultApp);
            std::wstring defaultAppName = PathFindFileNameW(defaultAppPath);

            // Remove .exe extension for comparison
            if (defaultAppName.getCount() > 4 &&
                _wcsicmp(defaultAppName.substring(defaultAppName.getCount() - 4), L".exe") == 0)
            {
                defaultAppName = defaultAppName.substring(0, defaultAppName.getCount() - 4);
            }

            // Try line number support for known editors
            if (_wcsicmp(defaultAppName, L"code") == 0 ||   // VS Code command line
                _wcsicmp(defaultAppName, L"Code") == 0 ||   // VS Code app
                _wcsicmp(defaultAppName, L"cursor") == 0 || // Cursor command line
                _wcsicmp(defaultAppName, L"Cursor") == 0)   // Cursor app
            {
                // Determine which command to look for
                String commandName = (_wcsicmp(defaultAppName, L"cursor") == 0 ||
                                      _wcsicmp(defaultAppName, L"Cursor") == 0)
                                       ? "cursor"
                                       : "code";

                // Try command in PATH first, then fallback to common locations
                Vector<String> commandPaths = {
                    commandName, // Try in PATH first
                };

                // Add common installation paths as fallbacks
                if (commandName == "code")
                {
                    commandPaths.insert(commandPaths.end(), {"C:\\Program Files\\Microsoft VS Code\\bin\\code.cmd", "C:\\Program Files (x86)\\Microsoft VS Code\\bin\\code.cmd"});

                    const char* username = std::getenv("USERNAME");

                    if (username)
                    {
                        String userPath = String("C:\\Users\\") + username + "\\AppData\\Local\\Programs\\Microsoft VS Code\\bin\\code.cmd";
                        commandPaths.append(userPath);
                    }
                }
                else if (commandName == "cursor")
                {
                    const char* username = std::getenv("USERNAME");

                    if (username)
                    {
                        String userPath = String("C:\\Users\\") + username + "\\AppData\\Local\\Programs\\cursor\\resources\\app\\bin\\cursor.cmd";
                        commandPaths.append(userPath);
                    }
                }

                // Try each command path with proper arguments
                for (const auto& cmdPath : commandPaths)
                {
                    Vector<String> arguments = {"--goto", filePath + ":" + StringUtilities::toString(lineNumber)};

                    if (executeCommand(cmdPath, arguments))
                        return true;
                }
            }
            else if (_wcsicmp(defaultAppName, L"notepad++") == 0) // Notepad++
            {
                std::wstring args = L"-n" + stringToWideString(StringUtilities::toString(lineNumber)) + L" \"" + wFilePath + L"\"";
                HINSTANCE result = ShellExecuteW(NULL, L"open", defaultAppPath, args, nullptr, SW_SHOWNORMAL);
                if (reinterpret_cast<INT_PTR>(result) > 32)
                    return true;
            }
            else if (_wcsicmp(defaultAppName, L"devenv") == 0) // Visual Studio
            {
                std::wstring args = L"/edit \"" + wFilePath + L"\" /command \"Edit.GoTo " + stringToWideString(StringUtilities::toString(lineNumber)) + L"\"";
                HINSTANCE result = ShellExecuteW(NULL, L"open", defaultAppPath, args, nullptr, SW_SHOWNORMAL);
                if (reinterpret_cast<INT_PTR>(result) > 32)
                    return true;
            }
        }

        // Fallback: open with default app (no line number support)
        return openFile(filePath);
    }

    bool WindowsSystemService::openDirectory(String const& directoryPath) const
    {
        std::wstring const wDirectoryPath = stringToWideString(directoryPath);

        HINSTANCE const result = ShellExecuteW(NULL, L"explore", wDirectoryPath, nullptr, nullptr, SW_SHOWNORMAL);
        return reinterpret_cast<INT_PTR>(result) > 32;
    }

    bool WindowsSystemService::openTerminalAt(String const& directoryPath) const
    {
        std::wstring const wDirectoryPath = stringToWideString(directoryPath);
        // Start cmd.exe at the directory
        std::wstring const command = L"/K cd /d \"" + wDirectoryPath + L"\"";
        HINSTANCE const result = ShellExecuteW(NULL, L"open", L"cmd.exe", command, wDirectoryPath, SW_SHOWNORMAL);
        return reinterpret_cast<INT_PTR>(result) > 32;
    }

    bool WindowsSystemService::showInFileExplorer(String const& filePath) const
    {
        std::wstring const wFilePath = stringToWideString(filePath);
        std::wstring const parameters = L"/select,\"" + wFilePath + L"\"";

        HINSTANCE const result = ShellExecuteW(NULL, L"open", L"explorer.exe", parameters, nullptr, SW_SHOWNORMAL);
        return reinterpret_cast<INT_PTR>(result) > 32;
    }

    bool WindowsSystemService::showFileProperties(String const& filePath) const
    {
        std::wstring const wFilePath = stringToWideString(filePath);
        // Use ShellExecute with "properties" verb to show Properties dialog
        HINSTANCE const result = ShellExecuteW(NULL, L"properties", wFilePath, nullptr, nullptr, SW_SHOWNORMAL);
        return reinterpret_cast<INT_PTR>(result) > 32;
    }

    String WindowsSystemService::showOpenFileDialog(
        String const& title,
        String const& defaultPath,
        Vector<std::pair<String, String>> const& filters) const
    {
        OPENFILENAMEW ofn = {};
        wchar_t szFile[MAX_PATH] = {0};

        std::wstring const wTitle = stringToWideString(title);
        std::wstring const wDefaultPath = stringToWideString(defaultPath);

        // Build filters with proper Windows formatting
        auto modifiedFilters = filters;
        int defaultFilterIndex = 1; // 1-based index for Windows

        // Convert clean extensions to Windows format (ext -> *.ext)
        for (auto& [description, extension] : modifiedFilters)
        {
            if (!extension.isEmpty() && !extension.starts_with("*."))
            {
                extension = "*." + extension;
                description = description + " (" + extension + ")";
            }
        }

        // Windows dialog already allows switching filters; callers can include an "All Files" entry if desired.

        std::wstring const wFilter = buildFilterStringW(modifiedFilters);

        ofn.lStructSize = sizeof(ofn);
        ofn.lpstrFile = szFile;
        ofn.nMaxFile = sizeof(szFile) / sizeof(szFile[0]);
        ofn.lpstrFilter = wFilter.isEmpty() ? nullptr : wFilter;
        ofn.nFilterIndex = defaultFilterIndex;
        ofn.lpstrFileTitle = nullptr;
        ofn.nMaxFileTitle = 0;
        ofn.lpstrInitialDir = wDefaultPath.isEmpty() ? nullptr : wDefaultPath;
        ofn.lpstrTitle = wTitle.isEmpty() ? nullptr : wTitle;
        ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST;

        if (GetOpenFileNameW(&ofn))
        {
            return wideStringToString(szFile);
        }

        return "";
    }

    String WindowsSystemService::showSaveFileDialog(
        String const& title,
        String const& defaultPath,
        Vector<std::pair<String, String>> const& filters) const
    {
        OPENFILENAMEW ofn = {};
        wchar_t szFile[MAX_PATH] = {0};

        std::wstring const wTitle = stringToWideString(title);
        std::wstring const wDefaultPath = stringToWideString(defaultPath);

        // Build filters with proper Windows formatting, optionally adding "All Files"
        auto modifiedFilters = filters;
        int defaultFilterIndex = 1; // 1-based index for Windows

        // Convert clean extensions to Windows format (ext -> *.ext)
        for (auto& [description, extension] : modifiedFilters)
        {
            if (!extension.isEmpty() && !extension.starts_with("*."))
            {
                extension = "*." + extension;
                description = description + " (" + extension + ")";
            }
        }

        // Callers can include an "All Files" entry when desired.

        std::wstring const wFilter = buildFilterStringW(modifiedFilters);

        ofn.lStructSize = sizeof(ofn);
        ofn.lpstrFile = szFile;
        ofn.nMaxFile = sizeof(szFile) / sizeof(szFile[0]);
        ofn.lpstrFilter = wFilter.isEmpty() ? nullptr : wFilter;
        ofn.nFilterIndex = defaultFilterIndex;
        ofn.lpstrFileTitle = nullptr;
        ofn.nMaxFileTitle = 0;
        ofn.lpstrInitialDir = wDefaultPath.isEmpty() ? nullptr : wDefaultPath;
        ofn.lpstrTitle = wTitle.isEmpty() ? nullptr : wTitle;
        ofn.Flags = OFN_PATHMUSTEXIST | OFN_OVERWRITEPROMPT;

        if (GetSaveFileNameW(&ofn))
        {
            return wideStringToString(szFile);
        }

        return "";
    }

    String WindowsSystemService::showSelectDirectoryDialog(
        String const& title,
        String const& defaultPath) const
    {
        // Use the newer IFileOpenDialog for better UX
        IFileOpenDialog* pFileOpen = nullptr;

        HRESULT hr = CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_ALL, IID_IFileOpenDialog, reinterpret_cast<void**>(&pFileOpen));
        if (FAILED(hr))
        {
            return "";
        }

        DWORD dwOptions;
        if (SUCCEEDED(pFileOpen->GetOptions(&dwOptions)))
        {
            pFileOpen->SetOptions(dwOptions | FOS_PICKFOLDERS);
        }

        if (!title.isEmpty())
        {
            std::wstring const wTitle = stringToWideString(title);
            pFileOpen->SetTitle(wTitle);
        }

        if (!defaultPath.isEmpty())
        {
            std::wstring const wDefaultPath = stringToWideString(defaultPath);
            IShellItem* psi = nullptr;
            if (SUCCEEDED(SHCreateItemFromParsingName(wDefaultPath, nullptr, IID_PPV_ARGS(&psi))))
            {
                pFileOpen->SetFolder(psi);
                psi->Release();
            }
        }

        String result;
        hr = pFileOpen->Show(NULL);
        if (SUCCEEDED(hr))
        {
            IShellItem* pItem;
            hr = pFileOpen->GetResult(&pItem);
            if (SUCCEEDED(hr))
            {
                PWSTR pszFilePath;
                hr = pItem->GetDisplayName(SIGDN_FILESYSPATH, &pszFilePath);
                if (SUCCEEDED(hr))
                {
                    result = wideStringToString(pszFilePath);
                    CoTaskMemFree(pszFilePath);
                }
                pItem->Release();
            }
        }

        pFileOpen->Release();
        return result;
    }

    String WindowsSystemService::knownFolderFromFOLDERID(REFKNOWNFOLDERID rfid) const
    {
        PWSTR pPath = nullptr;
        String result;
        if (SHGetKnownFolderPath(rfid, 0, NULL, &pPath) == S_OK)
        {
            result = wideStringToString(pPath);
            CoTaskMemFree(pPath);
        }
        return result;
    }

    String WindowsSystemService::getKnownFolderPath(KnownFolder folder) const
    {
        switch (folder)
        {
            case KnownFolder::Desktop:
                return knownFolderFromFOLDERID(FOLDERID_Desktop);
            case KnownFolder::Documents:
                return knownFolderFromFOLDERID(FOLDERID_Documents);
            case KnownFolder::Downloads:
                return knownFolderFromFOLDERID(FOLDERID_Downloads);
            case KnownFolder::Pictures:
                return knownFolderFromFOLDERID(FOLDERID_Pictures);
            case KnownFolder::Music:
                return knownFolderFromFOLDERID(FOLDERID_Music);
            case KnownFolder::VideosOrMovies:
                return knownFolderFromFOLDERID(FOLDERID_Videos);
            case KnownFolder::Home:
                return knownFolderFromFOLDERID(FOLDERID_Profile);
            default:
                return "";
        }
    }

    String WindowsSystemService::getAppDataDirectory(String const& appName) const
    {
        String const appData = getEnvironmentVariable("APPDATA");
        std::filesystem::path base = appData.isEmpty() ? std::filesystem::path(".") : std::filesystem::path(appData);
        std::filesystem::path path = base / appName;
        return path.string();
    }

    // Private helper methods

    std::wstring WindowsSystemService::stringToWideString(String const& str) const
    {
        if (str.isEmpty())
        {
            return {};
        }

        int const size = MultiByteToWideChar(CP_UTF8, 0, str, -1, nullptr, 0);
        std::wstring result(size - 1, 0);
        MultiByteToWideChar(CP_UTF8, 0, str, -1, result, size);

        return result;
    }

    String WindowsSystemService::wideStringToString(std::wstring const& wstr) const
    {
        if (wstr.isEmpty())
        {
            return {};
        }

        int const size = WideCharToMultiByte(CP_UTF8, 0, wstr, -1, nullptr, 0, nullptr, nullptr);
        String result(size - 1, 0);
        WideCharToMultiByte(CP_UTF8, 0, wstr, -1, result, size, nullptr, nullptr);

        return result;
    }

    HICON WindowsSystemService::extractIconFromFile(String const& path, SystemIconSize size) const
    {
        std::wstring const wPath = stringToWideString(path);

        SHFILEINFOW sfi = {};
        DWORD flags = SHGFI_ICON;

        switch (size)
        {
            case SystemIconSize::Small:
                flags |= SHGFI_SMALLICON;
                break;
            case SystemIconSize::Medium:
            case SystemIconSize::Large:
                flags |= SHGFI_LARGEICON;
                break;
            case SystemIconSize::ExtraLarge:
                flags |= SHGFI_LARGEICON;
                break;
        }

        if (SHGetFileInfoW(wPath, 0, &sfi, sizeof(sfi), flags))
        {
            return sfi.hIcon;
        }

        return NULL;
    }

    HICON WindowsSystemService::extractIconFromExtension(String const& extension, SystemIconSize size) const
    {
        String const tempFileName = "temp." + extension;
        std::wstring const wTempFileName = stringToWideString(tempFileName);

        SHFILEINFOW sfi = {};
        DWORD flags = SHGFI_ICON | SHGFI_USEFILEATTRIBUTES;

        switch (size)
        {
            case SystemIconSize::Small:
                flags |= SHGFI_SMALLICON;
                break;
            case SystemIconSize::Medium:
            case SystemIconSize::Large:
                flags |= SHGFI_LARGEICON;
                break;
            case SystemIconSize::ExtraLarge:
                flags |= SHGFI_LARGEICON;
                break;
        }

        if (SHGetFileInfoW(wTempFileName, FILE_ATTRIBUTE_NORMAL, &sfi, sizeof(sfi), flags))
        {
            return sfi.hIcon;
        }

        return NULL;
    }

    HICON WindowsSystemService::getSystemIconHandle(String const& iconName, SystemIconSize size) const
    {
        // Map icon names to system icons
        int iconIndex = -1;

        if (iconName == "folder")
        {
            iconIndex = SIID_FOLDER;
        }
        else if (iconName == "computer")
        {
            iconIndex = SIID_DESKTOPPC;
        }
        else if (iconName == "network")
        {
            iconIndex = SIID_WORLD;
        }
        else
        {
            return NULL;
        }

        HIMAGELIST const imageList = getImageListForSize(size);
        if (imageList == NULL)
        {
            return NULL;
        }

        return ImageList_GetIcon(imageList, iconIndex, ILD_NORMAL);
    }

    DWORD WindowsSystemService::iconSizeToShil(SystemIconSize size) const
    {
        switch (size)
        {
            case SystemIconSize::Small:
                return SHIL_SMALL;
            case SystemIconSize::Medium:
                return SHIL_LARGE;
            case SystemIconSize::Large:
                return SHIL_EXTRALARGE;
            case SystemIconSize::ExtraLarge:
                return SHIL_JUMBO;
            default:
                return SHIL_SMALL;
        }
    }

    int WindowsSystemService::iconSizeToPixels(SystemIconSize size) const
    {
        switch (size)
        {
            case SystemIconSize::Small:
                return 16;
            case SystemIconSize::Medium:
                return 32;
            case SystemIconSize::Large:
                return 48;
            case SystemIconSize::ExtraLarge:
                return 256;
            default:
                return 16;
        }
    }

    HIMAGELIST WindowsSystemService::getImageListForSize(SystemIconSize size) const
    {
        switch (size)
        {
            case SystemIconSize::Small:
                return systemImageListSmall;
            case SystemIconSize::Medium:
                return systemImageListMedium;
            case SystemIconSize::Large:
                return systemImageListLarge;
            case SystemIconSize::ExtraLarge:
                return systemImageListExtraLarge;
            default:
                return systemImageListSmall;
        }
    }

    void WindowsSystemService::initializeSystemImageLists()
    {
        SHFILEINFOW sfi = {};

        systemImageListSmall = reinterpret_cast<HIMAGELIST>(SHGetFileInfoW(
            L"",
            0,
            &sfi,
            sizeof(sfi),
            SHGFI_SYSICONINDEX | SHGFI_SMALLICON));

        systemImageListMedium = reinterpret_cast<HIMAGELIST>(SHGetFileInfoW(
            L"",
            0,
            &sfi,
            sizeof(sfi),
            SHGFI_SYSICONINDEX | SHGFI_LARGEICON));

        // For larger sizes, we might need to use SHGetImageList
        SHGetImageList(SHIL_EXTRALARGE, IID_IImageList, reinterpret_cast<void**>(&systemImageListLarge));
        SHGetImageList(SHIL_JUMBO, IID_IImageList, reinterpret_cast<void**>(&systemImageListExtraLarge));
    }

    void WindowsSystemService::finalizeSystemImageLists()
    {
        // System image lists are managed by the system, don't destroy them
        systemImageListSmall = NULL;
        systemImageListMedium = NULL;
        systemImageListLarge = NULL;
        systemImageListExtraLarge = NULL;
    }

    String WindowsSystemService::readRegistryString(HKEY rootKey, String const& subKey, String const& valueName) const
    {
        std::wstring const wSubKey = stringToWideString(subKey);
        std::wstring const wValueName = stringToWideString(valueName);

        HKEY hKey;
        if (RegOpenKeyExW(rootKey, wSubKey, 0, KEY_READ, &hKey) != ERROR_SUCCESS)
        {
            return "";
        }

        DWORD dataType;
        DWORD dataSize = 0;
        if (RegQueryValueExW(hKey, wValueName, nullptr, &dataType, nullptr, &dataSize) != ERROR_SUCCESS || dataType != REG_SZ)
        {
            RegCloseKey(hKey);
            return "";
        }

        std::wstring value(dataSize / sizeof(wchar_t) - 1, L'\0');
        if (RegQueryValueExW(hKey, wValueName, nullptr, nullptr, reinterpret_cast<LPBYTE>(value), &dataSize) == ERROR_SUCCESS)
        {
            RegCloseKey(hKey);
            return wideStringToString(value);
        }

        RegCloseKey(hKey);
        return "";
    }

    Vector<String> WindowsSystemService::readRegistrySubKeys(HKEY rootKey, String const& subKey) const
    {
        Vector<String> subKeys;
        std::wstring const wSubKey = stringToWideString(subKey);

        HKEY hKey;
        if (RegOpenKeyExW(rootKey, wSubKey, 0, KEY_READ, &hKey) != ERROR_SUCCESS)
        {
            return subKeys;
        }

        DWORD index = 0;
        wchar_t keyName[MAX_PATH];
        DWORD keyNameSize = MAX_PATH;

        while (RegEnumKeyExW(hKey, index, keyName, &keyNameSize, nullptr, nullptr, nullptr, nullptr) == ERROR_SUCCESS)
        {
            subKeys.append(wideStringToString(std::wstring(keyName, keyNameSize)));
            keyNameSize = MAX_PATH;
            ++index;
        }

        RegCloseKey(hKey);
        return subKeys;
    }

    String WindowsSystemService::buildFilterString(Vector<std::pair<String, String>> const& filters) const
    {
        if (filters.isEmpty())
        {
            return "";
        }

        std::ostringstream oss;
        for (auto const& [desc, pattern] : filters)
        {
            oss << desc << '\0'
                << pattern << '\0';
        }
        oss << '\0';

        return oss.str();
    }

    std::wstring WindowsSystemService::buildFilterStringW(Vector<std::pair<String, String>> const& filters) const
    {
        if (filters.isEmpty())
        {
            return L"";
        }

        std::wostringstream oss;
        for (auto const& [desc, pattern] : filters)
        {
            oss << stringToWideString(desc) << L'\0'
                << stringToWideString(pattern) << L'\0';
        }
        oss << L'\0';

        return oss.str();
    }

    bool WindowsSystemService::moveToTrash(String const& filePath) const
    {
        std::wstring const wFilePath = stringToWideString(filePath);

        // Need to null-terminate the path for SHFILEOPSTRUCT
        std::wstring nullTerminatedPath = wFilePath + L'\0';

        SHFILEOPSTRUCTW fileOp = {};
        fileOp.wFunc = FO_DELETE;
        fileOp.pFrom = nullTerminatedPath;
        fileOp.pTo = nullptr;
        fileOp.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION;
        fileOp.hNameMappings = nullptr;
        fileOp.lpszProgressTitle = nullptr;

        int result = SHFileOperationW(&fileOp);
        return result == 0 && !fileOp.fAnyOperationsAborted;
    }

    String WindowsSystemService::getContentDirectory() const
    {
        String const executableDir = getExecutableDirectory();
        return (std::filesystem::path(executableDir) / "Content").string();
    }

    String WindowsSystemService::getResourcePath(String const& relativePath) const
    {
        std::filesystem::path contentDir = getContentDirectory();
        return (contentDir / relativePath).string();
    }

    bool WindowsSystemService::openUrlImpl(String const& url) const
    {
        std::wstring const wUrl = stringToWideString(url);
        HINSTANCE const result = ShellExecuteW(NULL, L"open", wUrl, nullptr, nullptr, SW_SHOWNORMAL);
        return reinterpret_cast<INT_PTR>(result) > 32;
    }

    String WindowsSystemService::getExtensionsDirectory() const
    {
        String const executableDir = getExecutableDirectory();
        return (std::filesystem::path(executableDir) / "Extensions").string();
    }

    Color WindowsSystemService::getSystemAccentColor() const
    {
        // Try to get Windows system accent color using DWM API
        DWORD accentColor = 0;
        BOOL opaque = FALSE;

        // Use DwmGetColorizationColor for Windows 7+
        HRESULT hr = DwmGetColorizationColor(&accentColor, &opaque);
        if (SUCCEEDED(hr))
        {
            // Extract ARGB components from DWORD
            uint8 a = static_cast<uint8>((accentColor >> 24) & 0xFF);
            uint8 r = static_cast<uint8>((accentColor >> 16) & 0xFF);
            uint8 g = static_cast<uint8>((accentColor >> 8) & 0xFF);
            uint8 b = static_cast<uint8>(accentColor & 0xFF);

            // Use full alpha for UI purposes
            return Color::fromRGBA(r, g, b, 255);
        }

        // Fallback to Windows default blue
        return Color::fromRGB(0, 120, 212); // Windows 10/11 default blue
    }

    SystemService::ColorScheme WindowsSystemService::getSystemColorScheme() const
    {
        // Use Windows API to detect theme based on system colors
        COLORREF windowColor = GetSysColor(COLOR_WINDOW);
        COLORREF windowTextColor = GetSysColor(COLOR_WINDOWTEXT);

        // Calculate luminance of window background color
        BYTE r = GetRValue(windowColor);
        BYTE g = GetGValue(windowColor);
        BYTE b = GetBValue(windowColor);

        // Calculate relative luminance using standard formula
        double luminance = (0.2126 * r + 0.7152 * g + 0.0722 * b) / 255.0;

        // Dark mode typically has low luminance background (< 0.5)
        // Also check if text color is lighter than background as additional validation
        BYTE textR = GetRValue(windowTextColor);
        BYTE textG = GetGValue(windowTextColor);
        BYTE textB = GetBValue(windowTextColor);
        double textLuminance = (0.2126 * textR + 0.7152 * textG + 0.0722 * textB) / 255.0;

        // Dark mode: dark background with light text
        if (luminance < 0.5 && textLuminance > 0.5)
        {
            return ColorScheme::Dark;
        }

        // Try alternate approach using DWM API if available (Windows Vista+)
        HMODULE dwmapi = LoadLibraryA("dwmapi.dll");
        if (dwmapi)
        {
            typedef HRESULT(WINAPI * DwmGetColorizationColorFunc)(DWORD*, BOOL*);
            DwmGetColorizationColorFunc DwmGetColorizationColor =
                reinterpret_cast<DwmGetColorizationColorFunc>(
                    GetProcAddress(dwmapi, "DwmGetColorizationColor"));

            if (DwmGetColorizationColor)
            {
                DWORD colorizationColor;
                BOOL opaque;
                if (SUCCEEDED(DwmGetColorizationColor(&colorizationColor, &opaque)))
                {
                    // Extract RGB from colorization color
                    BYTE colR = static_cast<BYTE>((colorizationColor >> 16) & 0xFF);
                    BYTE colG = static_cast<BYTE>((colorizationColor >> 8) & 0xFF);
                    BYTE colB = static_cast<BYTE>(colorizationColor & 0xFF);

                    double colLuminance = (0.2126 * colR + 0.7152 * colG + 0.0722 * colB) / 255.0;

                    // Use colorization color luminance as additional hint
                    if (colLuminance < 0.3)
                    {
                        FreeLibrary(dwmapi);
                        return ColorScheme::Dark;
                    }
                }
            }
            FreeLibrary(dwmapi);
        }

        // Default to light theme if we can't determine conclusively
        return ColorScheme::Light;
    }

    bool WindowsSystemService::isSystemHighContrastEnabled() const
    {
        // Use the official Windows API to detect High Contrast mode
        HIGHCONTRAST hc = {};
        hc.cbSize = sizeof(HIGHCONTRAST);

        // SystemParametersInfo is the correct and official way to detect high contrast
        if (SystemParametersInfo(SPI_GETHIGHCONTRAST, sizeof(HIGHCONTRAST), &hc, 0))
        {
            return (hc.dwFlags & HCF_HIGHCONTRASTON) != 0;
        }

        // Fallback: Try alternate approach using GetSysColor
        // In high contrast mode, window colors are typically very contrasted
        COLORREF windowColor = GetSysColor(COLOR_WINDOW);
        COLORREF windowTextColor = GetSysColor(COLOR_WINDOWTEXT);

        // Calculate color difference - high contrast should have significant difference
        int rDiff = abs(GetRValue(windowColor) - GetRValue(windowTextColor));
        int gDiff = abs(GetGValue(windowColor) - GetGValue(windowTextColor));
        int bDiff = abs(GetBValue(windowColor) - GetBValue(windowTextColor));

        // If the difference is very high (close to maximum contrast), likely high contrast mode
        int avgDiff = (rDiff + gDiff + bDiff) / 3;
        if (avgDiff > 200) // Threshold for high contrast detection
        {
            return true;
        }

        return false;
    }

    void WindowsSystemService::setMainWindowHandle(void* hwnd)
    {
        mainWindowHandle = hwnd;
    }

    void* WindowsSystemService::getMainWindowHandle() const
    {
        return mainWindowHandle;
    }

    void WindowsSystemService::requestUserAttention(bool critical) const
    {
        HWND hwnd = static_cast<HWND>(mainWindowHandle);
        if (!hwnd)
        {
            hwnd = GetActiveWindow();
            if (!hwnd)
            {
                hwnd = GetForegroundWindow();
            }
        }

        if (!hwnd)
        {
            return;
        }
        FLASHWINFO fw = {};
        fw.cbSize = sizeof(FLASHWINFO);
        fw.hwnd = hwnd;
        fw.dwFlags = critical ? (FLASHW_ALL | FLASHW_TIMERNOFG) : (FLASHW_TRAY | FLASHW_TIMERNOFG);
        fw.uCount = 3;
        fw.dwTimeout = 0;
        FlashWindowEx(&fw);
    }

    bool WindowsSystemService::toggleFullScreen()
    {
        HWND hwnd = static_cast<HWND>(mainWindowHandle);

        if (!hwnd)
        {
            // Try to find the main window if not set
            hwnd = GetActiveWindow();
            if (!hwnd)
            {
                hwnd = GetForegroundWindow();
            }

            if (!hwnd)
            {
                return false;
            }
        }

        DWORD currentStyle = GetWindowLong(hwnd, GWL_STYLE);

        if (!isInFullScreenMode)
        {
            // Save current window state before going fullscreen
            if (!GetWindowPlacement(hwnd, &savedWindowPlacement))
            {
                return false;
            }
            savedWindowStyle = currentStyle;

            // Remove window decorations and go fullscreen
            DWORD newStyle = currentStyle & ~(WS_CAPTION | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU);
            SetWindowLong(hwnd, GWL_STYLE, newStyle);

            // Get monitor info for the window's current monitor
            HMONITOR monitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTOPRIMARY);
            MONITORINFO monitorInfo = {sizeof(MONITORINFO)};

            if (GetMonitorInfo(monitor, &monitorInfo))
            {
                // Set window to cover entire monitor
                SetWindowPos(hwnd, HWND_TOP, monitorInfo.rcMonitor.left, monitorInfo.rcMonitor.top, monitorInfo.rcMonitor.right - monitorInfo.rcMonitor.left, monitorInfo.rcMonitor.bottom - monitorInfo.rcMonitor.top, SWP_NOOWNERZORDER | SWP_FRAMECHANGED);

                isInFullScreenMode = true;
                return true;
            }
            else
            {
                // Restore original style if monitor info failed
                SetWindowLong(hwnd, GWL_STYLE, savedWindowStyle);
                return false;
            }
        }
        else
        {
            // Restore windowed mode
            SetWindowLong(hwnd, GWL_STYLE, savedWindowStyle);
            SetWindowPlacement(hwnd, &savedWindowPlacement);

            // Ensure the frame changes take effect
            SetWindowPos(hwnd, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);

            isInFullScreenMode = false;
            return true;
        }
    }

    bool WindowsSystemService::enterFullScreen()
    {
        HWND hwnd = static_cast<HWND>(mainWindowHandle);
        if (!hwnd)
        {
            hwnd = GetActiveWindow();
            if (!hwnd)
            {
                hwnd = GetForegroundWindow();
            }

            if (!hwnd)
            {
                return false;
            }
        }

        if (isInFullScreenMode)
        {
            return true;
        }

        DWORD currentStyle = GetWindowLong(hwnd, GWL_STYLE);
        if (!GetWindowPlacement(hwnd, &savedWindowPlacement))
        {
            return false;
        }
        savedWindowStyle = currentStyle;

        DWORD newStyle = currentStyle & ~(WS_CAPTION | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU);
        SetWindowLong(hwnd, GWL_STYLE, newStyle);

        HMONITOR monitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTOPRIMARY);
        MONITORINFO monitorInfo = {sizeof(MONITORINFO)};
        if (GetMonitorInfo(monitor, &monitorInfo))
        {
            SetWindowPos(hwnd, HWND_TOP, monitorInfo.rcMonitor.left, monitorInfo.rcMonitor.top, monitorInfo.rcMonitor.right - monitorInfo.rcMonitor.left, monitorInfo.rcMonitor.bottom - monitorInfo.rcMonitor.top, SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
            isInFullScreenMode = true;
            return true;
        }

        SetWindowLong(hwnd, GWL_STYLE, savedWindowStyle);
        return false;
    }

    bool WindowsSystemService::exitFullScreen()
    {
        HWND hwnd = static_cast<HWND>(mainWindowHandle);
        if (!hwnd)
        {
            hwnd = GetActiveWindow();
            if (!hwnd)
            {
                hwnd = GetForegroundWindow();
            }

            if (!hwnd)
            {
                return false;
            }
        }

        if (!isInFullScreenMode)
        {
            return true;
        }

        SetWindowLong(hwnd, GWL_STYLE, savedWindowStyle);
        SetWindowPlacement(hwnd, &savedWindowPlacement);
        SetWindowPos(hwnd, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        isInFullScreenMode = false;
        return true;
    }

    bool WindowsSystemService::isFullScreen() const
    {
        if (!isInFullScreenMode)
        {
            return false;
        }

        HWND hwnd = static_cast<HWND>(mainWindowHandle);
        if (!hwnd)
        {
            return false;
        }

        // Double-check by examining window style
        DWORD currentStyle = GetWindowLong(hwnd, GWL_STYLE);
        bool hasWindowDecorations = (currentStyle & (WS_CAPTION | WS_THICKFRAME)) != 0;

        // Also check if window covers the entire monitor
        HMONITOR monitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTOPRIMARY);
        MONITORINFO monitorInfo = {sizeof(MONITORINFO)};
        RECT windowRect;

        if (GetMonitorInfo(monitor, &monitorInfo) && GetWindowRect(hwnd, &windowRect))
        {
            bool coversFullMonitor =
                (windowRect.left <= monitorInfo.rcMonitor.left) &&
                (windowRect.top <= monitorInfo.rcMonitor.top) &&
                (windowRect.right >= monitorInfo.rcMonitor.right) &&
                (windowRect.bottom >= monitorInfo.rcMonitor.bottom);

            return !hasWindowDecorations && coversFullMonitor;
        }

        return !hasWindowDecorations;
    }

    bool WindowsSystemService::terminateProcess(int pid) const
    {
        if (pid <= 0)
        {
            return false;
        }
        String pidStr = StringUtilities::toString(pid);
        return executeCommand("taskkill", {"/PID", pidStr});
    }
}

bool WindowsSystemService::quitProcess(int pid) const
{
    if (pid <= 0)
    {
        return false;
    }
    // Graceful close: request window close
    String pidStr = StringUtilities::toString(pid);
    return executeCommand("taskkill", {"/PID", pidStr});
}

bool WindowsSystemService::forceQuitProcess(int pid) const
{
    if (pid <= 0)
    {
        return false;
    }
    String pidStr = StringUtilities::toString(pid);
    return executeCommand("taskkill", {"/F", "/PID", pidStr});
}

#endif
