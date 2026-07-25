#include "TextView.hpp"

#include "Mosaic/Builtins/Data/Text.hpp"
#include "Mosaic/UI/SearchBox.hpp"
#include "Mosaic/UI/Utilities.hpp"

namespace Mosaic
{
    TextView::TextView()
        : DocumentView(UI::ViewLayoutFlags::ToolBar)
    {
    }

    bool TextView::initialize()
    {
        registerSearchBox(&searchBox);
        return true;
    }

    void TextView::finalize()
    {
    }

    bool TextView::load()
    {
        textContent.removeAll();
        isLargeFile = false;

        auto& dataService = getService<Data::DataService>();

        auto decoderOption = dataService.getResourceDecoder(getResourceId());
        if (!decoderOption.hasValue())
        {
            return false;
        }

        Data::Decoder* decoderBase = decoderOption.getValue();
        if (decoderBase == nullptr)
        {
            return false;
        }

        TypeId const typeId = decoderBase->getTypeId();
        if (typeId != MOSAIC_TYPE_ID(Mosaic::Data::Text))
        {
            return false;
        }

        decoder = dynamic_cast<TextDecoder*>(decoderBase);
        if (decoder == nullptr)
        {
            return false;
        }

        isLargeFile = decoder->isLargeFileMode();

        if (isLargeFile)
        {
            textContent.removeAll();
            lineOffsets.removeAll();
            usize const totalLines = decoder->getTotalLines();
            for (usize i = 0; i < totalLines; ++i)
            {
                lineOffsets.append(static_cast<int>(i));
            }
            useClippedRendering = true;
        }
        else
        {
            StringView content = decoder->getContent();
            textContent = String(content);
            buildLineIndex();
        }
        return true;
    }

    void TextView::renderToolBar()
    {
        if (ImGui::beginChild("TextToolbar", ImVec2(0, ImGui::GetFrameHeight() + 8.0f), ImGui::ChildFlags::FrameStyle, ImGui::WindowFlags::NoScrollbar))
        {
            ImGui::sameLine();
            Mosaic::UI::togglePushButton("$(edit)##readonly", &useReadonlyEditor);

            if (ImGui::isItemHovered())
            {
                ImGui::setItemTooltip(useReadonlyEditor ? "Read-only Text" : "Optimized Text");
            }

            ImGui::sameLine();
            ImGui::SeparatorEx(ImGuiSeparatorFlags_Vertical);

            bool queryChanged = false;

            auto onEnter = [&]()
            {
                goToMatch(ImGui::GetIO().KeyShift ? -1 : +1);
            };

            if (searchBox.render("##find", searchQuery, "Find", 320.0f, onEnter))
            {
                queryChanged = true;
            }

            ImGui::sameLine();
            if (Mosaic::UI::togglePushButton("$(case-sensitive)", &searchCaseSensitive))
            {
                queryChanged = true;
            }

            if (ImGui::isItemHovered())
            {
                ImGui::setItemTooltip("Match Case (⌥⌘C)");
            }

            ImGui::sameLine();

            if (Mosaic::UI::togglePushButton("$(whole-word)", &searchWholeWord))
            {
                queryChanged = true;
            }

            if (ImGui::isItemHovered())
            {
                ImGui::setItemTooltip("Match Whole Word (⌥⌘W)");
            }

            ImGui::sameLine();

            bool const hasMatches = !searchMatches.isEmpty();
            bool const disableNav = searchQuery.isEmpty() || !hasMatches;
            if (disableNav)
                ImGui::beginDisabled();
            if (ImGui::smallButton("$(arrow-small-up)"))
            {
                if (hasMatches)
                {
                    goToMatch(-1);
                }
            }

            if (ImGui::isItemHovered())
            {
                ImGui::setItemTooltip("Previous Match (Shift+Enter)");
            }
            ImGui::sameLine();
            if (ImGui::smallButton("$(arrow-small-down)"))
            {
                if (hasMatches)
                {
                    goToMatch(+1);
                }
            }

            if (ImGui::isItemHovered())
            {
                ImGui::setItemTooltip("Next Match (Enter)");
            }

            if (disableNav)
                ImGui::endDisabled();

            ImGui::sameLine();
            int const total = static_cast<int>(searchMatches.getCount());
            int const cur = (currentMatchIndex >= 0) ? (currentMatchIndex + 1) : 0;
            if (searchQuery.isEmpty())
            {
                // nothing
            }
            else if (total == 0)
            {
                ImGui::textColored(ImVec4(1.0f, 0.35f, 0.35f, 1.0f), "No results");
            }
            else
            {
                ImGui::textDisabledFormat("{}/{}", cur, total);
            }

            if (queryChanged)
            {
                findAllMatches();
                if (!searchMatches.isEmpty())
                {
                    currentMatchIndex = 0;
                    int const start = searchMatches[0].first;
                    auto it = std::upper_bound(lineOffsets.begin(), lineOffsets.end(), start);
                    size_t const matchLineIndex = (it == lineOffsets.begin()) ? 0 : static_cast<size_t>((it - lineOffsets.begin()) - 1);
                    pendingScrollToLine = static_cast<int>(matchLineIndex);
                }
                else
                {
                    currentMatchIndex = -1;
                }
            }
        }

        ImGui::endChild();
    }

    void TextView::renderContent()
    {
        if (!isLargeFile && textContent.isEmpty())
        {
            return;
        }

        if (isLargeFile && decoder == nullptr)
        {
            return;
        }

        ImGui::beginChild("TextScroll", ImVec2(0, 0), ImGui::ChildFlags::None, ImGui::WindowFlags::HorizontalScrollbar);
        {
            ImVec2 const spacing = ImGui::getStyle().ItemSpacing;
            ImGui::pushStyleVar(ImGui::StyleVar::ItemSpacing, ImVec2(spacing.x, 0.0f));
            if (pendingScrollToLine >= 0)
            {
                float const lineAdvance = ImGui::GetTextLineHeight();
                ImGui::SetScrollY(lineAdvance * static_cast<float>(pendingScrollToLine));
                pendingScrollToLine = -1;
            }

            if (useReadonlyEditor && !isLargeFile)
            {
                ImGui::InputTextFlags flags = ImGui::InputTextFlags::ReadOnly;
                if (wrap)
                {
                    flags |= ImGui::InputTextFlags::NoHorizontalScroll;
                }

                ImVec2 const avail = ImGui::getContentSize();
                ImGui::inputTextMultiline("##TextReadonly", textContent, ImVec2(avail.x, avail.y), flags);
            }
            else
            {
                if (wrap)
                {
                    ImGui::PushTextWrapPos();
                }

                float const lineAdvance = ImGui::GetTextLineHeight();
                ImGuiListClipper clipper;
                clipper.Begin(static_cast<int>(getTotalLineCount()), lineAdvance);

                if (isLargeFile)
                {
                    int const displayCount = clipper.DisplayEnd - clipper.DisplayStart + 10;
                    updateLineCache(clipper.DisplayStart, displayCount);
                }

                while (clipper.Step())
                {
                    if (isLargeFile)
                    {
                        int const displayCount = clipper.DisplayEnd - clipper.DisplayStart + 10;
                        updateLineCache(clipper.DisplayStart, displayCount);
                    }

                    for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i)
                    {
                        StringView lineText = getLineText(i);

                        if (!lineText.isEmpty())
                        {
                            ImGui::text(lineText);
                        }
                        else
                        {
                            ImGui::NewLine();
                        }
                    }
                }

                if (wrap)
                {
                    ImGui::PopTextWrapPos();
                }
            }

            ImGui::popStyleVar();
        }
        ImGui::endChild();
    }

    void TextView::updateLineCache(int startLine, int lineCount)
    {
        if (!isLargeFile || decoder == nullptr)
        {
            return;
        }

        if (lineCacheStartIndex == startLine && lineCacheCount == lineCount)
        {
            return;
        }

        lineCache.removeAll();
        lineCache.reserve(static_cast<usize>(lineCount));

        for (int i = 0; i < lineCount; ++i)
        {
            int const lineIndex = startLine + i;
            if (lineIndex < static_cast<int>(decoder->getTotalLines()))
            {
                StringView lineView = decoder->getLine(static_cast<usize>(lineIndex));
                lineCache.append(String(lineView));
            }
            else
            {
                lineCache.append(String());
            }
        }

        lineCacheStartIndex = startLine;
        lineCacheCount = lineCount;
    }

    StringView TextView::getLineText(int lineIndex)
    {
        if (isLargeFile)
        {
            if (lineIndex >= lineCacheStartIndex && lineIndex < lineCacheStartIndex + lineCacheCount)
            {
                int const cacheIndex = lineIndex - lineCacheStartIndex;
                if (cacheIndex >= 0 && cacheIndex < static_cast<int>(lineCache.getCount()))
                {
                    return StringView(lineCache[static_cast<usize>(cacheIndex)]);
                }
            }
            return StringView();
        }

        int const start = lineOffsets[static_cast<size_t>(lineIndex)];
        int const end = (lineIndex + 1 < static_cast<int>(lineOffsets.getCount())) ? lineOffsets[static_cast<size_t>(lineIndex + 1)] : static_cast<int>(textContent.getCount());

        if (end > start)
        {
            return StringView(textContent).substring(static_cast<size_t>(start), static_cast<size_t>(end - start));
        }

        return StringView();
    }

    void TextView::buildLineIndex()
    {
        if (isLargeFile)
        {
            return;
        }

        lineOffsets.removeAll();
        lineOffsets.reserve(1024);
        lineOffsets.append(0);
        size_t const n = textContent.getCount();
        for (size_t i = 0; i < n; ++i)
        {
            char const c = textContent[i];
            if (c == '\n')
            {
                lineOffsets.append(static_cast<int>(i + 1));
            }
        }

        useClippedRendering = (n > 512 * 1024) || (lineOffsets.getCount() > 10000);

        findAllMatches();
    }

    bool TextView::isWordBoundary(char c)
    {
        return !std::isalnum(static_cast<unsigned char>(c)) && c != '_';
    }

    void TextView::findAllMatches()
    {
        searchMatches.removeAll();
        currentMatchIndex = -1;

        if (searchQuery.isEmpty() || textContent.isEmpty())
        {
            return;
        }

        String const& haystack = textContent;
        String needle = searchQuery;
        String haystackCmp;

        if (!searchCaseSensitive)
        {
            haystackCmp = haystack;

            for (char& c : haystackCmp)
            {
                c = static_cast<char>(::tolower(static_cast<unsigned char>(c)));
            }

            for (char& c : needle)
            {
                c = static_cast<char>(::tolower(static_cast<unsigned char>(c)));
            }
        }

        char const* data = haystack.asPointer();
        size_t const n = haystack.getCount();
        size_t const m = needle.getCount();
        size_t pos = 0;

        while (pos + m <= n)
        {
            size_t found = String::InvalidIndex;

            if (searchCaseSensitive)
            {
                found = haystack.findFirst(needle, pos);
            }
            else
            {
                found = haystackCmp.findFirst(needle, pos);
            }

            if (found == String::InvalidIndex)
            {
                break;
            }

            if (searchWholeWord)
            {
                bool leftOk = (found == 0) || isWordBoundary(data[found - 1]);
                bool rightOk = (found + m >= n) || isWordBoundary(data[found + m]);

                if (!(leftOk && rightOk))
                {
                    pos = found + 1;
                    continue;
                }
            }

            searchMatches.appendMake(static_cast<int>(found), static_cast<int>(found + m));
            pos = found + m;
        }
    }

    void TextView::goToMatch(int indexDelta)
    {
        if (searchMatches.isEmpty())
        {
            currentMatchIndex = -1;
            return;
        }

        if (currentMatchIndex < 0)
        {
            currentMatchIndex = 0;
        }
        else
        {
            currentMatchIndex = (currentMatchIndex + indexDelta) % static_cast<int>(searchMatches.getCount());
            if (currentMatchIndex < 0)
            {
                currentMatchIndex += static_cast<int>(searchMatches.getCount());
            }
        }

        int const start = searchMatches[static_cast<size_t>(currentMatchIndex)].first;
        auto it = std::upper_bound(lineOffsets.begin(), lineOffsets.end(), start);
        size_t const matchLineIndex = (it == lineOffsets.begin()) ? 0 : static_cast<size_t>((it - lineOffsets.begin()) - 1);
        pendingScrollToLine = static_cast<int>(matchLineIndex);
    }
}
