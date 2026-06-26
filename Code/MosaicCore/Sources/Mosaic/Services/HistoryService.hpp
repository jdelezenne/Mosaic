#pragma once

#include "Mosaic/Core/Optional.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"
#include "Mosaic/Data/DataSource.hpp"
#include "Mosaic/Services/Service.hpp"

namespace Mosaic
{
    struct HistoryEntry final
    {
        Data::ResourceLocation location;
        String decoderId;
        String documentViewId;
        int64 timestamp = 0;

        bool operator==(HistoryEntry const& other) const;
    };

    class HistoryService final : public Service
    {
    private:
        bool initialized = false;
        Vector<HistoryEntry> recentEntries;
        usize maxEntries = 20;

    public:
        HistoryService();
        ~HistoryService() override;

        bool initialize() override;
        void finalize() override;

        bool isInitialized() const override
        {
            return initialized;
        }

        void setMaximumEntries(usize value);
        usize getMaximumEntries() const;

        void addEntry(Data::ResourceLocation const& location, Optional<String> const& decoderId = nilOption, Optional<String> const& documentViewId = nilOption);
        void removeEntry(usize index);
        void removeAll();

        Vector<HistoryEntry> const& getEntries() const;
        Optional<HistoryEntry> getEntry(usize index) const;

    private:
        void add(Data::ResourceLocation const& location, String const& decoderId, String const& documentViewId);
        int64 getCurrentTimestamp() const;
        String getSessionFilePath() const;
        void loadSession();
        void saveSession();
    };
}
