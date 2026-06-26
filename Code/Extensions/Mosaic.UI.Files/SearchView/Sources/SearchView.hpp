#pragma once

#include "FileSearcher.hpp"
#include "FileService.hpp"
#include "Mosaic/UI/DropdownButton.hpp"

#include "Mosaic/Storage/FileSystem.hpp"
#include "Mosaic/UI/LoadingSpinner.hpp"
#include "Mosaic/UI/ToolView.hpp"

#include <atomic>
#include <mutex>
#include <thread>

namespace Mosaic
{
    namespace UI
    {
        class FileService;
    }

    enum class SearchMatchMode
    {
        Any,
        All
    };

    struct SearchCriterion
    {
        enum class ValueType
        {
            String,
            Number,
            Date
        } type = ValueType::String;
        enum class Field
        {
            None,
            Filename,
            FileType,
            DocumentType,
            FileSize,
            ModifiedDate
        } field = Field::None;

        enum class Operator
        {
            Contains,
            Equals,
            NotEquals,
            StartsWith,
            EndsWith,
            IsGreaterThan,
            IsLessThan,
            IsGreaterOrEqual,
            IsLessOrEqual
        } op = Operator::Contains;

        String value;
    };

    struct SearchState
    {
        String sourcePath;
        bool includeSubfolders = true;
        SearchMatchMode matchMode = SearchMatchMode::Any;
        Vector<SearchCriterion> criteria;
    };

    class SearchView final : public UI::ToolView, public UI::IFileSystemView
    {
    private:
        std::unique_ptr<FileSystem> fileSystem;
        UI::FileService* fileService = nullptr;

        String sourcePath;
        bool includeSubfolders = true;
        SearchMatchMode matchMode = SearchMatchMode::Any;
        Vector<SearchCriterion> criteria;

        // History (most recent first)
        Vector<SearchState> history;
        size_t maxHistory = 20;

        Vector<FileEntry> results;
        std::mutex resultsMutex;
        HashSet<String> resultPathSet;
        String activeContextPath;

        LoadingSpinner loadingSpinner;
        UI::DropdownButton historyDropdownButton;

        // Layout state
        bool showCriteriaPanel = true;
        bool useVerticalSplit = true; // true: left/right; false: top/bottom
        float leftWidth = 360.0f;
        float topHeight = 220.0f;

        std::atomic<bool> isSearching{false};
        std::atomic<bool> cancelRequested{false};
        std::thread worker;
        std::unique_ptr<Mosaic::Files::IFileSearcher> fileSearcher;

        int selectedResultIndex = -1;

    public:
        SearchView();
        ~SearchView() override;

        bool initialize() override;
        void finalize() override;
        void update() override;
        // UI::IFileSystemView
        FileSystem* getFileSystem() const override
        {
            return fileSystem.get();
        }

        String const& getCurrentPath() const override
        {
            return sourcePath;
        }

        Vector<FileEntry> getSelectedFiles() const override
        {
            if (!activeContextPath.isEmpty())
            {
                return {fileSystem->getEntry(activeContextPath)};
            }

            if (selectedResultIndex >= 0 && static_cast<size_t>(selectedResultIndex) < results.getCount())
            {
                return {results[static_cast<size_t>(selectedResultIndex)]};
            }

            return {};
        }

        void navigateToPath(String const& path) override
        {
            // Set as source and refresh search
            const_cast<SearchView*>(this)->sourcePath = path;
            const_cast<SearchView*>(this)->startSearch();
        }

    protected:
        void renderContent() override;
        void renderToolBar() override;

    private:
        void renderCriteriaPanel();
        void renderResultsPanel();
        void renderHistoryMenu();

        void startSearch();
        void stopSearch();
        void searchWorker();
        void clearSearch();
        void pushHistory();

        bool matchesAll(FileEntry const& e) const;
        bool matchesAny(FileEntry const& e) const;
        bool matches(FileEntry const& e, SearchCriterion const& c) const;
        bool hasValidCriteria() const;
        bool refresh() override;
        void registerViewSettings(UI::ViewSettings& settings) override;
        void saveViewState(UI::ViewSettings const& settings) const override;
        void loadViewState(UI::ViewSettings const& settings) override;
    };
}
