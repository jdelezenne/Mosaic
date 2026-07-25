#pragma once

#include "Mosaic/Core/Foundation.hpp"
#include "Ark/Strings/UUID.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Data/DataService.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/UI/SearchBox.hpp"
#include "Mosaic/UI/ToolView.hpp"

namespace Mosaic::UI
{
    class AssociationsView final : public ToolView
    {
    private:
        SettingsService* settings = nullptr;
        Data::DataService* dataService = nullptr;
        SearchBox searchBox;
        String filter;
        int groupMode = 0; // 0: By Extension, 1: By Data Type

        struct DecoderRow
        {
            String decoderId;
            Vector<Data::DataType> types;
        };

        struct EncoderRow
        {
            String encoderId;
            Data::DataType type;
        };

        HashMap<String, Vector<DecoderRow>> extensionToDecoders;
        HashMap<String, Vector<EncoderRow>> extensionToEncoders;
        HashMap<String, Ark::UUID> decoderOwnerId; // decoderId -> owning extension UUID

        void rebuildIndex();
        void renderGroupedByType();
        String makeTypeTooltip(Vector<Data::DataType> const& types) const;
        String makeTypeJoinedNames(Vector<Data::DataType> const& types) const;
        String makeDecoderLabel(String const& decoderId) const;
        String makeEncoderLabel(String const& encoderId) const;
        String makeDocumentLabel(String const& viewId) const;
        String getPreferredFor(String const& ext) const;
        void setPreferredFor(String const& ext, StringView decoderId) const;
        String getPreferredEncoderFor(String const& ext) const;
        void setPreferredEncoderFor(String const& ext, StringView encoderId) const;
        String getDefaultDocumentFor(String const& ext) const;
        void setDefaultDocumentFor(String const& ext, StringView viewId) const;

    public:
        AssociationsView(SettingsService* settingsService, Data::DataService* ds);

        bool initialize() override;

    protected:
        void renderToolBar() override;
        void renderContent() override;
    };
}
