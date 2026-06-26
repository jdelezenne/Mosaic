#pragma once

#include "Mosaic/Core/LogTarget.hpp"
#include "Mosaic/Services/LogService.hpp"

namespace Mosaic::Logging
{
    // LogService target that bridges new logging system to existing LogService
    class LogServiceTarget final : public LogTarget
    {
    private:
        LogService* logService;

    public:
        explicit LogServiceTarget(LogService* service)
            : logService(service)
        {
        }

        ~LogServiceTarget() override = default;

        void log(LogEntry const& entry) override
        {
            if (!logService || !shouldLog(entry.level))
            {
                return;
            }

#if MOSAIC_ENABLE_SOURCE_LOCATION
            logService->log(entry.level, entry.category, entry.message, entry.sourceLocation);
#else
            logService->log(entry.level, entry.category, entry.message);
#endif
        }

        // Get the underlying LogService for direct access if needed
        LogService const* getLogService() const
        {
            return logService;
        }
    };
}
