#include "FileSearcher.hpp"

#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Storage/Platform/PlatformFileSystem.hpp"

#include <algorithm>

namespace Mosaic::Files
{
    static long long parseDate(String const& s)
    {
        int y = 0, m = 0, d = 0;
        char s1 = 0, s2 = 0;
        if (sscanf(s.asPointer(), "%d%c%d%c%d", &y, &s1, &m, &s2, &d) == 5)
            return static_cast<long long>(y) * 10000LL + static_cast<long long>(m) * 100LL + static_cast<long long>(d);
        return 0LL;
    }

    static bool icaseFind(String const& h, String const& n)
    {
        if (n.isEmpty())
            return true;
        String H = Mosaic::StringUtilities::toLower(h);
        String N = Mosaic::StringUtilities::toLower(n);
        return H.contains(N);
    }

    static bool matches(FileEntry const& e, SearchCriterion const& c)
    {
        using Field = SearchCriterion::Field;
        using Op = SearchCriterion::Operator;
        String lhs;
        switch (c.field)
        {
            case Field::None:
                lhs.removeAll();
                break;
            case Field::Filename:
                lhs = e.name;
                break;
            case Field::FileType:
                lhs = e.extension;
                break;  // raw extension comparison
            case Field::DocumentType:
            {
                // Placeholder: later integrate with data service for high-level types (Image/Text/...)
                lhs = e.extension;
                break;
            }
            case Field::FileSize:
                lhs = StringUtilities::toString(e.size);
                break;
            case Field::ModifiedDate:
                lhs = StringUtilities::toString((long long)std::chrono::duration_cast<std::chrono::seconds>(e.modifiedTime.time_since_epoch()).count());
                break;
        }

        auto const& rhs = c.value;
        switch (c.op)
        {
            case Op::Contains:
                return icaseFind(lhs, rhs);

            case Op::Equals:
                if (c.type == SearchCriterion::ValueType::String)
                {
                    return StringUtilities::toLower(lhs) == StringUtilities::toLower(rhs);
                }
                return lhs == rhs;

            case Op::NotEquals:
                if (c.type == SearchCriterion::ValueType::String)
                {
                    return StringUtilities::toLower(lhs) != StringUtilities::toLower(rhs);
                }
                return lhs != rhs;

            case Op::StartsWith:
                if (c.type == SearchCriterion::ValueType::String)
                {
                    return StringUtilities::toLower(lhs).findLast(StringUtilities::toLower(rhs), 0) == 0;
                }
                return lhs.findLast(rhs, 0) == 0;

            case Op::EndsWith:
                if (c.type == SearchCriterion::ValueType::String)
                {
                    String HL = StringUtilities::toLower(lhs);
                    String RR = StringUtilities::toLower(rhs);
                    return HL.endsWith(RR);
                }
                return lhs.endsWith(rhs);

            case Op::IsGreaterThan:
                if (c.type == SearchCriterion::ValueType::Date)
                {
                    return parseDate(lhs) > parseDate(rhs);
                }
                return StringUtilities::tryParseInt64(lhs).getValueOr(0) > StringUtilities::tryParseInt64(rhs).getValueOr(0);

            case Op::IsLessThan:
                if (c.type == SearchCriterion::ValueType::Date)
                {
                    return parseDate(lhs) < parseDate(rhs);
                }
                return StringUtilities::tryParseInt64(lhs).getValueOr(0) < StringUtilities::tryParseInt64(rhs).getValueOr(0);

            case Op::IsGreaterOrEqual:
                if (c.type == SearchCriterion::ValueType::Date)
                {
                    return parseDate(lhs) >= parseDate(rhs);
                }
                return StringUtilities::tryParseInt64(lhs).getValueOr(0) >= StringUtilities::tryParseInt64(rhs).getValueOr(0);

            case Op::IsLessOrEqual:
                if (c.type == SearchCriterion::ValueType::Date)
                {
                    return parseDate(lhs) <= parseDate(rhs);
                }
                return StringUtilities::tryParseInt64(lhs).getValueOr(0) <= StringUtilities::tryParseInt64(rhs).getValueOr(0);
        }

        return false;
    }

    static bool matchesAll(FileEntry const& e, Vector<SearchCriterion> const& criteria)
    {
        for (auto const& c : criteria)
        {
            if (!matches(e, c))
            {
                return false;
            }
        }
        return true;
    }

    static bool matchesAny(FileEntry const& e, Vector<SearchCriterion> const& criteria)
    {
        for (auto const& c : criteria)
        {
            if (matches(e, c))
            {
                return true;
            }
        }
        return criteria.isEmpty();
    }

    void PlatformFileSearcher::start(SearchRequest const& request, SearchResultCallback onResult, SearchDoneCallback onDone, SearchErrorCallback onError)
    {
        cancelRequested = false;
        if (worker.joinable())
            worker.join();
        worker = std::thread(
            [=, this]() mutable
            {
                std::unique_ptr<FileSystem> owned;
                FileSystem* fs = request.fileSystem;
                if (fs == nullptr)
                {
                    owned = std::make_unique<PlatformFileSystem>();
                    fs = owned.get();
                }
                auto push = [&](FileEntry const& e)
                {
                    if (onResult)
                        onResult(e);
                };
                try
                {
                    if (request.includeSubfolders)
                    {
                        auto progress = [&](String const& current, size_t)
                        {
                            if (cancelRequested.load())
                                return;

                            if (current.isEmpty())
                                return;
                            try
                            {
                                FileEntry e = fs->getEntry(current);
                                if (e.isRegularFile())
                                {
                                    bool ok = request.matchMode == SearchMatchMode::All ? matchesAll(e, request.criteria) : matchesAny(e, request.criteria);
                                    if (ok)
                                        push(e);
                                }
                            }
                            catch (...)
                            {
                            }
                        };
                        (void)fs->listRecursive(request.sourcePath, nullptr, progress);
                    }
                    else
                    {
                        for (auto const& e : fs->list(request.sourcePath))
                        {
                            if (cancelRequested.load())
                                break;

                            if (e.isDirectory())
                                continue;
                            bool ok = request.matchMode == SearchMatchMode::All ? matchesAll(e, request.criteria) : matchesAny(e, request.criteria);

                            if (ok)
                                push(e);
                        }
                    }
                }
                catch (std::exception const& ex)
                {
                    if (onError)
                        onError(ex.what());
                }
                if (onDone)
                    onDone();
            });
        worker.detach();
    }

    void PlatformFileSearcher::cancel()
    {
        cancelRequested = true;
    }
}
