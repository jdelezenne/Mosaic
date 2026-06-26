#pragma once

#include "SearchTypes.hpp"

#include <atomic>
#include <thread>

namespace Mosaic::Files
{
    class IFileSearcher
    {
    public:
        virtual ~IFileSearcher() = default;
        virtual void start(SearchRequest const& request, SearchResultCallback onResult, SearchDoneCallback onDone, SearchErrorCallback onError) = 0;
        virtual void cancel() = 0;
    };

    class PlatformFileSearcher final : public IFileSearcher
    {
    public:
        void start(SearchRequest const& request, SearchResultCallback onResult, SearchDoneCallback onDone, SearchErrorCallback onError) override;
        void cancel() override;

    private:
        std::atomic<bool> cancelRequested{false};
        std::thread worker;
    };
}
