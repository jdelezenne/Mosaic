#pragma once

#include "FtpService.hpp"

#include "Mosaic/UI/ToolView.hpp"

#include <atomic>
#include <mutex>
#include <thread>

namespace Mosaic
{
    class FtpView final : public UI::ToolView
    {
    private:
        bool initialized = false;

        FtpService service;

        bool connected = false;
        bool loggedIn = false;

        String host;
        int port = 21;
        String user;
        String pass;
        String path;

        String portStr;
        Vector<Mosaic::String> listing;
        Vector<FtpService::FtpEntry> entries;
        Vector<bool> logSelected;

        // Async
        enum class Operation
        {
            None,
            Connecting,
            Listing,
        };
        std::atomic<bool> isWorking{false};
        Operation currentOp = Operation::None;
        std::thread worker;
        std::mutex entriesMutex;
        String lastError;
        bool pendingAutoList = false;
        String pendingListPath;

    public:
        FtpView();
        ~FtpView() override
        {
            joinWorker();
        }

        bool initialize() override;
        void finalize() override;
        protected:
        void renderContent() override;
        void renderToolBar() override;
        void renderStatusBar() override;
        bool refresh() override;

        bool cancelCurrentOperation()
        {
            joinWorker();
            return true;
        }

    private:
        void renderStatusbar(float statusBarHeight);
        void renderContentPanel();
        void renderLogPanel();

        void startConnectAsync();
        void startListAsync(String const& p);
        void startDisconnect();
        void joinWorker();
    };
}
