
void MainWindow::handleFileActionFromView(FileInfo const& file, String const& action)
{
#if 0
        auto extractIfNeeded = [this, &file]() -> String
        {
            View* focusedView = viewService->getFocusedView();
            if (focusedView == nullptr || focusedView->getViewTypeId() != String("document.files"))
            {
                return "";
            }
            FilesView* fileView = dynamic_cast<FilesView*>(focusedView);
            if (fileView == nullptr)
            {
                return "";
            }
            FileSystem* enumerator = fileView->getFileSystem();
            if (enumerator == nullptr || file.isDirectory())
            {
                return "";
            }

            String const tempDir = systemService ? systemService->getTempDirectory() : std::filesystem::temp_directory_path().string();
            std::filesystem::path const outDir = std::filesystem::path(tempDir) / "Mosaic" / "Extracted";
            FileUtilities::createDirectories(outDir);
            String const baseName = file.name.isEmpty() ? "extracted" : file.name;
            auto timestamp = std::chrono::steady_clock::now().time_since_epoch().count();
            std::filesystem::path const sessionDir = outDir / StringUtilities::toString(timestamp);
            FileUtilities::createDirectories(sessionDir);
            std::filesystem::path destPath = sessionDir / baseName;

            if (enumerator->getType() == EnumeratorType::Archive)
            {
                if (ArchiveEnumerator* archiveEnum = dynamic_cast<ArchiveEnumerator*>(enumerator))
                {
                    if (archiveEnum->extractEntry(file.fullPath, destPath.string()))
                    {
                        return destPath.string();
                    }
                }
            }
            // For disk images we stream content directly via DataAccessService; no extraction here
            return "";
        };

        if (action == "open")
        {
            // Prefer opening in-app via providers; extract if coming from an archive
            String extracted = extractIfNeeded();
            if (!extracted.isEmpty())
            {
                createDocumentView(extracted);
                return;
            }
            handleFileOpen(file);
        }
        else if (action == "open_new_tab")
        {
            // Open selected folder/file in a new Files tab (for folders: navigate to that path)
            // Create a new File Browser document view rooted at the target path
            createDocumentView(file.fullPath.isEmpty() ? file.name : file.fullPath);
        }
        else if (action == "open_as_game")
        {
            // Open the selected folder as a Game view (runs detection)
            if (FileUtilities::isDirectory(std::filesystem::path(file.fullPath)))
            {
                String const id = String("document.game_") + file.fullPath;
                // Use GameDocumentProvider route
                createDocumentView(file.fullPath);
            }
        }
        else if (action == "open_with_text")
        {
            // Force Text provider regardless of default
            String extracted = extractIfNeeded();
            String const path = extracted.isEmpty() ? file.fullPath : extracted;
            String viewId = viewService->createDocumentViewWithProvider(path, "document.text");
            if (!viewId.isEmpty())
            {
                viewService->focusView(viewId);
            }
        }
        else if (action == "open_with_binary")
        {
            // Force Hex provider regardless of default
            String extracted = extractIfNeeded();
            String const path = extracted.isEmpty() ? file.fullPath : extracted;
            String viewId = viewService->createDocumentViewWithProvider(path, "document.hex");
            if (!viewId.isEmpty())
            {
                viewService->focusView(viewId);
            }
        }
        else if (action.starts_with("open_with_provider:"))
        {
            // Open with specific provider: "open_with_provider:id"
            String id = action.substring(19); // Remove "open_with_provider:" prefix
            String extracted = extractIfNeeded();
            String const path = extracted.isEmpty() ? file.fullPath : extracted;
            String viewId = viewService->createDocumentViewWithProvider(path, id);
            if (!viewId.isEmpty())
            {
                viewService->focusView(viewId);
            }
        }
        else if (action == "open_with_palette")
        {
            // Force Palette view
            std::unique_ptr<View> v = std::make_unique<PaletteView>(String("document.palette_") + StringUtilities::toString(rand()), file.fullPath, Vector<uint8>{});
            String id = viewService->addExternalView(std::move(v));
            if (!id.isEmpty())
                viewService->focusView(id);
        }
        else if (action == "open_with_image")
        {
            // Force Image view (use ImageDocumentProvider default path)
            createDocumentView(file.fullPath);
        }
        else if (action == "open_system_default")
        {
            // For container entries (archive or disk image), extract to a temp path then open with system
            View* focusedView = viewService->getFocusedView();
            if (focusedView != nullptr && focusedView->getViewTypeId() == String("document.files"))
            {
                String const tempDir = systemService ? systemService->getTempDirectory() : std::filesystem::temp_directory_path().string();
                std::filesystem::path const outDir = std::filesystem::path(tempDir) / "Mosaic" / "Extracted";
                    FileUtilities::createDirectories(outDir);
                String const baseName = file.name.isEmpty() ? "extracted" : file.name;
                auto timestamp = std::chrono::steady_clock::now().time_since_epoch().count();
                std::filesystem::path const sessionDir = outDir / StringUtilities::toString(timestamp);
                FileUtilities::createDirectories(sessionDir);
                std::filesystem::path destPath = sessionDir / baseName;

                FilesView* fileView = dynamic_cast<FilesView*>(focusedView);
                if (fileView != nullptr)
                {
                    FileSystem* enumerator = fileView->getFileSystem();

                    if (enumerator != nullptr)
                    {
                        bool ok = false;
                        if (enumerator->getType() == EnumeratorType::Archive)
                        {
                            if (auto* archiveEnum = dynamic_cast<ArchiveEnumerator*>(enumerator))
                            {
                                ok = archiveEnum->extractEntry(file.fullPath, destPath.string());
                            }
                        }
                        else if (enumerator->getType() == EnumeratorType::DiskImage)
                        {
                            if (auto* diskEnum = dynamic_cast<DiskImageEnumerator*>(enumerator))
                            {
                                ok = diskEnum->exportEntry(file.fullPath, destPath.string());
                            }
                        }

                        if (ok && systemService != nullptr)
                        {
                            systemService->openFile(destPath.string());
                            return;
                        }
                    }
                }
            }
            // Fallback: open directly
            if (systemService != nullptr)
            {
                systemService->openFile(file.fullPath);
            }
        }
        else if (action == "extract")
        {
            // Prompt for output directory and extract current selection or whole container
            View* focusedView = viewService->getFocusedView();
            if (focusedView != nullptr && focusedView->getViewTypeId() == String("document.files"))
            {
                FilesView* fileView = dynamic_cast<FilesView*>(focusedView);
                if (fileView != nullptr)
                {
                    FileSystem* enumerator = fileView->getFileSystem();

                    if (enumerator != nullptr && systemService != nullptr)
                    {
                        // For single-file selection: Save dialog should point to a file path
                        // For directory/root selection: Save dialog points to a folder path
                        // Default name/path in dialog: selected item's name; if root, use container display name
                        String const defaultName = (!file.name.isEmpty()) ? file.name : (enumerator->getDisplayName());
                        std::filesystem::path const seeded = std::filesystem::path(systemService->getTempDirectory()) / defaultName;
                        String targetPath = systemService->showSaveFileDialog(
                            file.isDirectory() || file.fullPath.isEmpty() ? "Select output folder" : "Select output file",
                            seeded.string());
#ifdef __APPLE__
                        restoreFocusAfterDialog();
#endif
                        if (!targetPath.isEmpty())
                        {
                            bool ok = false;
                            (void)ok; // TODO: Add proper error handling for extraction operations
                            if (enumerator->getType() == EnumeratorType::Archive)
                            {
                                if (auto* archiveEnum = dynamic_cast<ArchiveEnumerator*>(enumerator))
                                {
                                    // If a file is selected (non-directory), extract just that entry; otherwise extract all
                                    if (file.fullPath.isEmpty() || file.fullPath == archiveEnum->getRootPath() || file.isDirectory())
                                    {
                                        ok = archiveEnum->extractAll(targetPath);
                                    }
                                    else
                                    {
                                        // Target is the exact file chosen in the Save dialog
                                        ok = archiveEnum->extractEntry(file.fullPath, targetPath);
                                    }
                                }
                            }
                            else if (enumerator->getType() == EnumeratorType::DiskImage)
                            {
                                if (auto* diskEnum = dynamic_cast<DiskImageEnumerator*>(enumerator))
                                {
                                    if (file.fullPath.isEmpty() || file.isDirectory())
                                    {
                                        // Export all entries recursively
                                        Vector<FileInfo> all = diskEnum->enumerateDirectoryRecursive("");
                                        ok = true;
                                        for (auto const& e : all)
                                        {
                                            if (e.isDirectory())
                                                continue;
                                            std::filesystem::path dest = std::filesystem::path(targetPath) / e.fullPath; // preserve internal path
                                            FileUtilities::createDirectories(dest.parent_path());
                                            if (!diskEnum->exportEntry(e.fullPath, dest.string()))
                                                ok = false;
                                        }
                                    }
                                    else
                                    {
                                        // Single file to exact Save path
                                        ok = diskEnum->exportEntry(file.fullPath, targetPath);
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        else if (action == "extract_archive" || action == "extract_diskimage")
        {
            // Default to the archive/image name in the dialog (seed full path for name field)
            std::filesystem::path const seeded = std::filesystem::path(systemService->getTempDirectory()) / (file.name.isEmpty() ? std::filesystem::path(file.fullPath).filename().string() : file.name);
            String const outDir = systemService->showSaveFileDialog("Select output folder for extraction", seeded.string());
#ifdef __APPLE__
            restoreFocusAfterDialog();
#endif
            if (outDir.isEmpty())
                return;

            bool ok = false;
            if (action == "extract_archive")
            {
                if (Provider* base = extensionService->getProviderForFile(file.fullPath, "archive"))
                {
                    if (auto* prov = dynamic_cast<ArchiveProvider*>(base))
                    {
                        if (!prov->getIsArchiveOpen())
                            prov->openArchive(file.fullPath);
                        ArchiveEnumerator enumr(prov, file.fullPath, systemService);
                        if (enumr.openArchive())
                            ok = enumr.extractAll(outDir);
                    }
                }
            }
            else if (action == "extract_diskimage")
            {
                if (Provider* base = extensionService->getProviderForFile(file.fullPath, "diskimage"))
                {
                    if (auto* prov = dynamic_cast<DiskImageProvider*>(base))
                    {
                        DiskImageEnumerator enumr(prov, file.fullPath, systemService);
                        if (enumr.openImage())
                        {
                            Vector<FileInfo> all = enumr.enumerateDirectoryRecursive("");
                            ok = true;
                            for (auto const& e : all)
                            {
                                if (e.isDirectory())
                                    continue;
                                // Preserve folder structure from image
                                std::filesystem::path dest = std::filesystem::path(outDir) / e.fullPath;
                                FileUtilities::createDirectories(dest.parent_path());
                                if (!enumr.exportEntry(e.fullPath, dest.string()))
                                    ok = false;
                            }
                        }
                    }
                }
            }

            if (ok)
            {
                // Optionally reveal in settings; currently default off (respect setting when added)
            }
        }
        else if (action == "add_to_favorites")
        {
            Vector<View*> const navViews = viewService->getViewsByType("tool.navigation");
            if (!navViews.isEmpty())
            {
                if (NavigationView* nav = dynamic_cast<NavigationView*>(navViews[0]))
                {
                    String const path = file.isDirectory() ? file.fullPath : std::filesystem::path(file.fullPath).parent_path().string();

                    if (!path.isEmpty())
                    {
                        nav->addFavorite(path);
                    }
                }
            }
        }
        else if (action == "reveal")
        {
            // Reveal file in system file manager (Finder/Explorer)
            systemService->showInFileExplorer(file.fullPath);
        }
        else if (action == "show_in_enclosing_folder")
        {
            // Open a FilesView showing the parent directory and select this file
            String parentPath;
            String targetFileName;

            if (file.isDirectory())
            {
                // For directories, show the parent and select the directory itself
                parentPath = std::filesystem::path(file.fullPath).parent_path().string();
                targetFileName = std::filesystem::path(file.fullPath).filename().string();
            }
            else
            {
                // For files, show the containing directory and select the file
                parentPath = std::filesystem::path(file.fullPath).parent_path().string();
                targetFileName = std::filesystem::path(file.fullPath).filename().string();
            }

            if (!parentPath.isEmpty())
            {
                // Store the target file selection for after the view is created
                pendingFileSelections[parentPath] = targetFileName;

                // Create a new FilesView for the parent directory
                String viewId = viewService->createDocumentView(parentPath);
                // Selection will be handled in onViewCreated callback
            }
        }
        else if (action == "open_terminal")
        {
            // Open terminal at file's directory
            if (systemService != nullptr)
            {
                String directoryPath = file.isDirectory() ? file.fullPath : std::filesystem::path(file.fullPath).parent_path().string();
                systemService->openTerminalAt(directoryPath);
            }
        }
        else if (action == "show_properties")
        {
            handleFileProperties(file);
        }
#endif
}
