#pragma once

#include "Mosaic/Storage/FileEntry.hpp"
#include "Mosaic/Storage/FileSystem.hpp"

#include <functional>

namespace Mosaic::Files
{
    enum class SearchMatchMode
    {
        Any,
        All,
    };

    struct SearchCriterion
    {
        enum class Field
        {
            None,
            Filename,
            FileType,
            DocumentType,
            FileSize,
            ModifiedDate,
        } field = Field::None;

        enum class ValueType
        {
            String,
            Number,
            Date,
        } type = ValueType::String;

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
            IsLessOrEqual,
        } op = Operator::Contains;

        String value;
    };

    struct SearchRequest
    {
        String sourcePath;
        bool includeSubfolders = true;
        SearchMatchMode matchMode = SearchMatchMode::Any;
        Vector<SearchCriterion> criteria;
        FileSystem* fileSystem = nullptr;
    };

    using SearchResultCallback = std::function<void(FileEntry const&)>;
    using SearchDoneCallback = std::function<void()>;
    using SearchErrorCallback = std::function<void(String const&)>;
}
