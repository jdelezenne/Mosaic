#pragma once

#include "Mosaic/Builtins/Decoders/TextDecoder.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"
#include "Mosaic/Data/DataHandle.hpp"
#include "Mosaic/UI/DocumentView.hpp"

namespace Mosaic
{
    class TextView final : public UI::DocumentView
    {
    private:
        Mosaic::UI::SearchBox searchBox;

        TextDecoder* decoder = nullptr;
        String textContent;

        bool isLargeFile = false;
        bool wrap = false;
        Vector<int> lineOffsets;
        bool useClippedRendering = false;
        String searchQuery;
        bool searchCaseSensitive = false;
        bool searchWholeWord = false;
        Vector<std::pair<int, int>> searchMatches;
        int currentMatchIndex = -1;
        int pendingScrollToLine = -1;
        bool useReadonlyEditor = false;
        Vector<String> lineCache;
        int lineCacheStartIndex = -1;
        int lineCacheCount = 0;

    public:
        TextView();
        bool initialize() override;
        void finalize() override;
        bool load() override;

    protected:
        void renderToolBar() override;
        void renderContent() override;

    private:
        void buildLineIndex();
        void findAllMatches();
        void goToMatch(int indexDelta);
        void updateLineCache(int startLine, int lineCount);
        StringView getLineText(int lineIndex);
        static bool isWordBoundary(char c);

        usize getTotalLineCount() const
        {
            if (isLargeFile && decoder != nullptr)
            {
                return decoder->getTotalLines();
            }

            return lineOffsets.getCount();
        }
    };
}
