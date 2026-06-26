#pragma once

#include "SearchTypes.hpp"


namespace Mosaic::UI
{
    class SearchCriteriaPanel final
    {
    public:
        Files::SearchRequest request;

        SearchCriteriaPanel();

        bool hasValidCriteria() const;
        void render();
    };
}


