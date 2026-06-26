#include "ProcessSampler.hpp"
#include "ProcessTypes.hpp"

#include "Mosaic/Core/HashMap.hpp"
#include "Mosaic/Core/Vector.hpp"
#include "Mosaic/Core/String.hpp"

#include <chrono>

#import <Foundation/Foundation.h>
#import <AppKit/AppKit.h>
#import <sys/sysctl.h>
#import <libproc.h>
#import <pwd.h>
#import <mach/mach.h>
#import <AppKit/NSRunningApplication.h>

namespace Mosaic
{
    class MacProcessSampler final : public ProcessSampler
    {
    private:
        struct CpuTimes
        {
            uint64 totalTicks = 0;
            std::chrono::steady_clock::time_point ts;
        };

        HashMap<int, CpuTimes> lastByPid;

    public:
        bool initialize() override;
        void finalize() override;
        Vector<ProcessInfo> sampleProcesses() override;
    };

    bool MacProcessSampler::initialize()
    {
        lastByPid.removeAll();
        return true;
    }

    void MacProcessSampler::finalize()
    {
        lastByPid.removeAll();
    }

    static String uidToName(uid_t uid)
    {
        struct passwd* pw = getpwuid(uid);

        if (pw != nullptr && pw->pw_name != nullptr)
        {
            return String(pw->pw_name);
        }

        return String();
    }

    Vector<ProcessInfo> MacProcessSampler::sampleProcesses()
    {
        Vector<ProcessInfo> out;

        int numProcs = proc_listpids(PROC_ALL_PIDS, 0, nullptr, 0);
        if (numProcs <= 0)
        {
            return out;
        }

        Vector<pid_t> pids;
        pids.resize(static_cast<size_t>(numProcs));
        int bytes = proc_listpids(PROC_ALL_PIDS, 0, pids.asMutablePointer(), static_cast<int>(pids.getCount() * sizeof(pid_t)));
        int count = bytes > 0 ? bytes / static_cast<int>(sizeof(pid_t)) : 0;

        auto now = std::chrono::steady_clock::now();
        for (int i = 0; i < count; ++i)
        {
            pid_t pid = pids[i];
            if (pid <= 0)
            {
                continue;
            }

            // Use PROC_PIDTASKALLINFO to avoid requiring task_for_pid privileges
            proc_taskallinfo tai{};
            int tiSize = proc_pidinfo(pid, PROC_PIDTASKALLINFO, 0, &tai, sizeof(tai));
            if (tiSize <= 0)
            {
                continue;
            }

            ProcessInfo info;
            info.pid = static_cast<int>(pid);
            info.name = (tai.pbsd.pbi_name[0] != 0) ? String(tai.pbsd.pbi_name) : String("(unknown)");
            char pathbuf[PROC_PIDPATHINFO_MAXSIZE] = {0};
            int pathLen = proc_pidpath(pid, pathbuf, sizeof(pathbuf));
            if (pathLen > 0)
            {
                info.execPath = String(pathbuf);
            }
            // Resolve owning application path when available
            @autoreleasepool
            {
                NSRunningApplication* app = [NSRunningApplication runningApplicationWithProcessIdentifier:pid];
                if (app != nil)
                {
                    NSString* bundlePath = [[app bundleURL] path];

                    if (bundlePath != nil)
                    {
                        info.appPath = String([[bundlePath stringByStandardizingPath] UTF8String]);
                    }
                }
            }

            info.user = uidToName(tai.pbsd.pbi_uid);
            info.parentPid = static_cast<int>(tai.pbsd.pbi_ppid);
            info.nice = static_cast<int>(tai.pbsd.pbi_nice);
            info.startTimeSec = static_cast<uint64>(tai.pbsd.pbi_start_tvsec);
            info.threadCount = static_cast<int>(tai.ptinfo.pti_threadnum);
            info.memoryBytes = static_cast<uint64>(tai.ptinfo.pti_resident_size);

            uint64 const totalNs = static_cast<uint64>(tai.ptinfo.pti_total_user) + static_cast<uint64>(tai.ptinfo.pti_total_system);
            auto iter = lastByPid.find(pid);
            if (iter == lastByPid.end())
            {
                lastByPid[pid] = CpuTimes{totalNs, now};
                info.cpuPercent = 0.0;
            }
            else
            {
                CpuTimes& prev = iter->second;
                double dt = std::chrono::duration<double>(now - prev.ts).count();
                uint64 deltaNs = (totalNs > prev.totalTicks) ? (totalNs - prev.totalTicks) : 0;
                double cpu = dt > 0.0 ? (static_cast<double>(deltaNs) / 1.0e9) / dt * 100.0 : 0.0;

                if (cpu < 0.0)
                {
                    cpu = 0.0;
                }

                info.cpuPercent = cpu;
                prev.totalTicks = totalNs;
                prev.ts = now;
            }

            out.append(std::move(info));
        }

        return out;
    }

    std::unique_ptr<ProcessSampler> createProcessSampler()
    {
        return std::make_unique<MacProcessSampler>();
    }
}
