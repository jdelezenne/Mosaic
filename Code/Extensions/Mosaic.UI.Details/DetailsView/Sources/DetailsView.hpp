#pragma once

#include "Mosaic/Core/HashMap.hpp"
#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Core/TypeInfo/TypeRegistry.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Data/Decoder.hpp"
#include "Mosaic/Extensions/ExtensionService.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/SelectionService.hpp"
#include "Mosaic/Storage/FileEntry.hpp"
#include "Mosaic/Storage/VolumeInfo.hpp"
#include "Mosaic/UI/PreviewProvider.hpp"
#include "Mosaic/UI/SystemIconCache.hpp"
#include "Mosaic/UI/ToolView.hpp"

#include <atomic>

namespace Mosaic
{
    class DetailsView final : public UI::ToolView
    {
    private:
        SystemService* systemService = nullptr;
        ExtensionService* extensionService = nullptr;
        SelectionService* selectionService = nullptr;

        SystemIconService* systemIconService = nullptr;
        String currentIconPath;
        bool currentIconIsDirectory = false;
        String currentFallbackEmoji;
        String currentDisplayName;

        struct PreviewInfo
        {
            bool isLoading = false;
            bool hasError = false;
            String errorMessage;
            String type;  // Image/Text/Generic
            String description;
            HashMap<String, String> metadata;
            String textPreview;
            std::unique_ptr<UI::PreviewPanel> panel;
        } previewInfo;
        
        SharedPtr<Data::Decoder> currentDecoder;

        Vector<std::pair<String, String>> infoTable;
        struct MetaRow
        {
            String key;
            String displayValue;
            bool isVector = false;
            bool isOptional = false;
            bool isMap = false;
            bool isSet = false;
            Mosaic::TypeId vectorTypeId;
            size_t vectorCount = 0;
            void const* containerPtr = nullptr;  // for field-backed vectors
            bool isProperty = false;
            Mosaic::FieldDescriptor const* field = nullptr;
            Mosaic::PropertyDescriptor const* prop = nullptr;
            void const* ownerPayload = nullptr;  // for property-backed vectors
            Mosaic::TypeId valueTypeId;          // type id of the value for tooltip
            Mosaic::TypeId containerTypeId;      // for vectors: the container type id
            bool isCompound = false;             // non-vector structured type with subfields/properties
            Mosaic::TypeId compoundTypeId;       // type id of the compound value
            void const* valuePtr = nullptr;      // pointer to the actual value instance
        };
        Vector<MetaRow> metadataRows;
        int inspectorSelectedRow = -1;
        HashMap<void const*, size_t> vectorVisibleCount;  // pagination per vector instance

        CallbackHandle selectionChangedHandle = INVALID_CALLBACK_HANDLE;

        // UI state
        bool hasSelection = false;

        bool applyNextSectionExpand = false;

        std::atomic<bool> deferredExpandRequested{false};

        bool overviewOpen = true;
        bool metadataOpen = true;
        bool previewOpen = true;

        // Volume usage (for root selections)
        bool currentIsVolumeRoot = false;
        Mosaic::VolumeInfo currentVolumeInfo{};

    public:
        DetailsView();
        ~DetailsView() override;

        bool initialize() override;
        void finalize() override;
        void registerViewSettings(UI::ViewSettings& settings) override;
        void saveViewState(UI::ViewSettings const& settings) const override;
        void loadViewState(UI::ViewSettings const& settings) override;

    protected:
        void renderContent() override;

    private:
        void onSelectionChanged(Vector<SelectionItem> const& items);

        void buildOverviewForFile(FileEntry const& file);
        void buildOverviewForDataHandle(Data::DataHandle const& handle);

        void renderOverview();
        void renderMetadata();
        void renderPreview();
        void renderInfoRow(String const& label, String const& value);
        void renderEllipsizedValue(String const& text);
        void renderCompound(TypeRegistry const& registry,
                            TypeDescriptor const* typeDesc,
                            void const* instancePtr,
                            int& rowIndex,
                            int depth);

        void renderFieldRow(TypeRegistry const& registry,
                            TypeDescriptor const* ownerType,
                            void const* instancePtr,
                            FieldDescriptor const& field,
                            int& rowIndex);

        void renderPropertyRow(TypeRegistry const& registry,
                               TypeDescriptor const* ownerType,
                               void const* instancePtr,
                               PropertyDescriptor const& prop,
                               int& rowIndex);
        
        void populateMetaRowFromTypeDescriptor(
            TypeRegistry const& registry,
            TypeDescriptor const* desc,
            void const* valuePtr,
            MetaRow& row);
        
        void renderFieldOrPropertyRow(
            TypeRegistry const& registry,
            TypeDescriptor const* ownerType,
            void const* instancePtr,
            String const& name,
            TypeId typeId,
            void const* valuePtr,
            int& rowIndex,
            bool isProperty);

        String stringifyFieldValue(Mosaic::TypeRegistry const& registry,
                                   Mosaic::TypeDescriptor const* typeDesc,
                                   Mosaic::FieldDescriptor const& field,
                                   void const* payload) const;

        String stringifyValueByType(Mosaic::TypeRegistry const& registry,
                                    Mosaic::TypeId typeId,
                                    size_t valueSize,
                                    void const* valuePtr) const;

        String prettyLabel(String const& raw) const
        {
            bool useActual = Mosaic::ExtensionSettings::get<bool>("ui/useActualTypeNames");
            if (useActual)
            {
                return raw;
            }

            String base = raw;
            if (base.startsWith("Get") && base.getCount() > 3)
            {
                base = base.substring(3);
            }

            String s = StringUtilities::toDisplayName(base);
            if (!s.isEmpty())
            {
                unsigned char ch = static_cast<unsigned char>(s[0]);
                s[0] = static_cast<char>(std::toupper(ch));
            }

            return s;
        }
    };
}
