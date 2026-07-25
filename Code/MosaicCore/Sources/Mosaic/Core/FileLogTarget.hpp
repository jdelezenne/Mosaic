#pragma once

#include "Mosaic/Core/LogTarget.hpp"

#include "Mosaic/Storage/FileUtilities.hpp"
#include "Mosaic/Core/Deque.hpp"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <fstream>
#include <iomanip>
#include <mutex>
#include <sstream>
#include <thread>

namespace Mosaic
{
    namespace Logging
    {
        // File log target that writes to a specified log file
        class FileLogTarget : public LogTarget
        {
        private:
            Path logFilePath;
            mutable std::ofstream logFile;
            mutable std::mutex fileMutex;
            Deque<LogEntry> entryQueue;
            std::mutex queueMutex;
            std::condition_variable queueCv;
            std::thread workerThread;
            std::atomic<bool> stopWorker{false};

            // Configuration
            usize maxFileSize = 10ull * 1024ull * 1024ull; // 10MB default
            usize maxBackupFiles = 5;                      // Keep 5 backup files
            usize maxQueueSize = 8192;                     // Bounded queue size
            usize flushEveryEntries = 128;                 // Periodic flush threshold
            usize rotateCheckInterval = 256;               // Check rotation every N entries
            std::chrono::milliseconds flushInterval{200};  // Periodic time-based flush

            // State
            usize currentSizeBytes = 0; // Tracked file size
            usize pendingSinceLastFlush = 0;
            usize sinceLastRotateCheck = 0;

        public:
            // Constructor that takes the log file path
            explicit FileLogTarget(Path const& filePath)
                : logFilePath(filePath)
            {
                // Ensure the directory exists
                FileUtilities::createDirectories(Mosaic::Path(logFilePath.parentPath().string()));

                // Open the log file in append mode
                logFile.open(std::string(logFilePath.string()), std::ios::app);

                // Initialize size tracking
                currentSizeBytes = FileUtilities::exists(logFilePath) ? FileUtilities::fileSize(logFilePath) : 0;

                // Start background writer
                workerThread = std::thread([this]()
                                           {
                                               this->runWorker();
                                           });
            }

            ~FileLogTarget() override
            {
                stopWorker.store(true, std::memory_order_relaxed);
                queueCv.notify_all();
                if (workerThread.joinable())
                {
                    workerThread.join();
                }

                std::lock_guard<std::mutex> lock(fileMutex);
                if (logFile.is_open())
                {
                    logFile.flush();
                    logFile.close();
                }
            }

            void log(LogEntry const& entry) override
            {
                if (!shouldLog(entry.level))
                {
                    return;
                }

                std::unique_lock<std::mutex> qlock(queueMutex);
                if (entryQueue.getCount() >= maxQueueSize)
                {
                    // Drop oldest to keep queue bounded
                    entryQueue.popFront();
                }
                entryQueue.append(entry);
                qlock.unlock();
                queueCv.notify_one();
            }

            // Configuration methods
            void setMaxFileSize(usize sizeInBytes)
            {
                std::lock_guard<std::mutex> lock(fileMutex);
                maxFileSize = sizeInBytes;
            }

            void setMaxBackupFiles(usize count)
            {
                std::lock_guard<std::mutex> lock(fileMutex);
                maxBackupFiles = count;
            }

            Path const& getLogFilePath() const
            {
                return logFilePath;
            }

        private:
            String formatTimestamp(std::chrono::system_clock::time_point const& timestamp) const
            {
                auto timeValue = std::chrono::system_clock::to_time_t(timestamp);
                auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                              timestamp.time_since_epoch()) %
                          1000;

                std::ostringstream ss;
                ss << std::put_time(std::localtime(&timeValue), "%Y-%m-%d %H:%M:%S");
                ss << "." << std::setfill('0') << std::setw(3) << ms.count();
                return ss.str();
            }

            bool shouldRotateLog() const
            {
                if (!logFile.is_open())
                {
                    return false;
                }
                return currentSizeBytes >= maxFileSize;
            }

            void rotateLog()
            {
                if (!logFile.is_open())
                {
                    return;
                }

                logFile.close();

                // Rotate existing backup files (log.4 -> log.5, log.3 -> log.4, etc.)
                for (usize i = maxBackupFiles; i > 1; --i)
                {
                    Path oldBackup = logFilePath.string() + "." + StringUtilities::toString(i - 1);

                    Path newBackup = logFilePath.string() + "." + StringUtilities::toString(i);

                    if (FileUtilities::exists(oldBackup))
                    {
                        FileUtilities::rename(oldBackup, newBackup);
                    }
                }

                // Move current log to .1
                Path backup = logFilePath.string() + ".1";

                FileUtilities::rename(logFilePath, backup);

                // Reopen the log file (now empty)
                logFile.open(std::string(logFilePath.string()), std::ios::app);
                currentSizeBytes = FileUtilities::exists(logFilePath) ? FileUtilities::fileSize(logFilePath) : 0;
                pendingSinceLastFlush = 0;
                sinceLastRotateCheck = 0;
            }

            void runWorker()
            {
                std::vector<LogEntry> localBatch;
                localBatch.reserve(256);

                while (true)
                {
                    // Wait for entries or timeout for periodic flush
                    std::unique_lock<std::mutex> qlock(queueMutex);
                    queueCv.wait_for(qlock, flushInterval, [this]()
                                     {
                                         return stopWorker.load(std::memory_order_relaxed) || !entryQueue.isEmpty();
                                     });

                    if (entryQueue.isEmpty() && stopWorker.load(std::memory_order_relaxed))
                    {
                        break;
                    }

                    while (!entryQueue.isEmpty() && localBatch.size() < 512)
                    {
                        localBatch.push_back(std::move(entryQueue.front()));
                        entryQueue.popFront();
                    }
                    qlock.unlock();

                    if (!localBatch.empty())
                    {
                        std::lock_guard<std::mutex> flock(fileMutex);
                        if (logFile.is_open())
                        {
                            for (auto const& e : localBatch)
                            {
                                // Format single line
                                std::ostringstream line;
                                line << "[" << formatTimestamp(e.timestamp) << "] "
                                     << "[" << Logging::levelToString(e.level) << "] "
                                     << e.category << ": " << e.message << '\n';
                                std::string s = line.str();
                                logFile.write(s.data(), static_cast<std::streamsize>(s.size()));
                                currentSizeBytes += s.size();
                                ++pendingSinceLastFlush;
                                ++sinceLastRotateCheck;

                                if (sinceLastRotateCheck >= rotateCheckInterval)
                                {
                                    if (shouldRotateLog())
                                    {
                                        rotateLog();
                                    }
                                    sinceLastRotateCheck = 0;
                                }
                            }

                            if (pendingSinceLastFlush >= flushEveryEntries)
                            {
                                logFile.flush();
                                pendingSinceLastFlush = 0;
                            }
                        }
                    }
                    else
                    {
                        std::lock_guard<std::mutex> flock(fileMutex);
                        if (logFile.is_open() && pendingSinceLastFlush > 0)
                        {
                            logFile.flush();
                            pendingSinceLastFlush = 0;
                        }
                    }

                    localBatch.clear();
                }

                // Final flush on shutdown
                std::lock_guard<std::mutex> flock(fileMutex);
                if (logFile.is_open())
                {
                    logFile.flush();
                }
            }
        };
    }
}
