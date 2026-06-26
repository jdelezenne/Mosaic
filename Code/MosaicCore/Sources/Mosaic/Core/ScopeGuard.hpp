#pragma once

#include <utility>

namespace Mosaic::Core
{
    template <typename F>
    class ScopeExit
    {
    private:
        F func;
        bool active;

    public:
        explicit ScopeExit(F f) noexcept
            : func(std::move(f))
            , active(true)
        {
        }

        ScopeExit(ScopeExit&& other) noexcept
            : func(std::move(other.func))
            , active(other.active)
        {
            other.active = false;
        }

        ScopeExit(ScopeExit const&) = delete;
        ScopeExit& operator=(ScopeExit const&) = delete;

        ~ScopeExit()
        {
            if (active)
            {
                func();
            }
        }

        void release() noexcept
        {
            active = false;
        }
    };

    template <typename F>
    ScopeExit<F> makeScopeExit(F&& f)
    {
        return ScopeExit<F>(std::forward<F>(f));
    }
}
