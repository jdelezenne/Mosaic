#include "DetailsView.hpp"

#include "Mosaic/Data/DataService.hpp"
#include "Mosaic/Data/DataSource.hpp"
#include "Mosaic/Data/Decoder.hpp"
#include "Mosaic/Extensions/ExtensionService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Storage/FileStream.hpp"
#include "Mosaic/Storage/FileSystem.hpp"
#include "Mosaic/Storage/FileUtilities.hpp"
#include "Mosaic/UI/Utilities.hpp"
#include "Mosaic/UI/ViewService.hpp"

#include <format>
#include <thread>

namespace Mosaic
{
    DetailsView::DetailsView()
        : UI::ToolView(UI::ViewLayoutFlags::ContentScroll)
    {
    }

    DetailsView::~DetailsView()
    {
        finalize();
    }

    bool DetailsView::initialize()
    {
        systemService = MOSAIC_SERVICE(SystemService);
        extensionService = MOSAIC_SERVICE(ExtensionService);
        selectionService = MOSAIC_SERVICE(SelectionService);
        systemIconService = MOSAIC_SERVICE(SystemIconService);

        if (selectionService != nullptr)
        {
            selectionChangedHandle = selectionService->onSelectionChanged(
                [this](Vector<SelectionItem> const& items)
                {
                    onSelectionChanged(items);
                });
        }

        onSelectionChanged(selectionService != nullptr ? selectionService->getSelection() : Vector<SelectionItem>{});

        return true;
    }

    void DetailsView::finalize()
    {
        if (selectionService != nullptr && selectionChangedHandle != INVALID_CALLBACK_HANDLE)
        {
            selectionService->removeCallback(selectionChangedHandle);
            selectionChangedHandle = INVALID_CALLBACK_HANDLE;
        }
    }

    void DetailsView::onSelectionChanged(Vector<SelectionItem> const& items)
    {
        hasSelection = !items.isEmpty();
        metadataRows.removeAll();
        currentIsVolumeRoot = false;
        currentVolumeInfo = {};
        currentDecoder.reset();

        if (items.isEmpty())
        {
            infoTable.removeAll();
            previewInfo = PreviewInfo{};
            currentIconPath.removeAll();
            currentIconIsDirectory = false;
            currentFallbackEmoji.removeAll();
            currentDisplayName.removeAll();
            applyNextSectionExpand = true;
            return;
        }

        infoTable.removeAll();
        previewInfo = PreviewInfo{};
        currentIconPath.removeAll();
        currentIconIsDirectory = false;
        currentFallbackEmoji.removeAll();
        currentDisplayName.removeAll();
        vectorVisibleCount.removeAll();

        SelectionItem const& primary = items.front();

        if (primary.typeId == getTypeId<FileEntry>())
        {
            auto* entry = static_cast<FileEntry*>(primary.payload);
            if (entry != nullptr)
            {
                buildOverviewForFile(*entry);

                bool const isVolume = (entry->type == EntryType::Volume) || FileUtilities::isRootPath(entry->path);
                if (isVolume && std::holds_alternative<VolumeEntryExtras>(entry->extras))
                {
                    auto const& v = std::get<VolumeEntryExtras>(entry->extras);
                    currentVolumeInfo.totalSize = v.totalSize;
                    currentVolumeInfo.freeSize = v.freeSize;
                    currentVolumeInfo.usedSize = v.usedSize;
                    currentIsVolumeRoot = true;

                    if (!v.fileSystem.isEmpty())
                    {
                        infoTable.emplaceLast("File System", v.fileSystem);
                    }

                    uint64 const total = currentVolumeInfo.totalSize;
                    uint64 const used = currentVolumeInfo.usedSize > 0 ? currentVolumeInfo.usedSize : (total >= currentVolumeInfo.freeSize ? (total - currentVolumeInfo.freeSize) : 0);
                    uint64 const free = currentVolumeInfo.freeSize;

                    infoTable.emplaceLast("Total", FileUtilities::formatFileSize(total));
                    infoTable.emplaceLast("Used", FileUtilities::formatFileSize(used));
                    infoTable.emplaceLast("Free", FileUtilities::formatFileSize(free));
                }

                bool const decodeEnabled = ExtensionSettings::get<bool>("decodeSelectionForDetails");
                if (decodeEnabled && entry->isRegularFile())
                {
                    previewInfo.panel.reset();
                    previewInfo.type.removeAll();
                    previewInfo.isLoading = true;

                    String const target = entry->path;
                    String const displayName = currentDisplayName;
                    std::thread(
                        [this, target, displayName]()
                        {
                            auto& dataService = getService<Data::DataService>();

                            Data::ResourceLocation location;
                            location.kind = Data::ResourceKind::File;
                            location.value = Data::FileLocation{target};

                            auto resourceResult = dataService.openResource(location);
                            if (resourceResult.isError())
                            {
                                previewInfo.isLoading = false;
                                return;
                            }

                            Data::DataService::ResourceId resourceId = resourceResult.getValue();

                            auto decoderSharedOption = dataService.getResourceDecoderShared(resourceId);
                            if (!decoderSharedOption.hasValue())
                            {
                                dataService.closeResource(resourceId);
                                previewInfo.isLoading = false;
                                return;
                            }

                            SharedPtr<Data::Decoder> decoder = decoderSharedOption.getValue();
                            TypeId typeId = decoder->getTypeId();
                            String const extension = Mosaic::Path(target).extension();
                            Data::DataHandle handle(Data::DataType{typeId, Data::FileExtension{extension}}, decoder);

                            // Ensure selection did not change while decoding
                            bool stillSelected = false;

                            if (selectionService)
                            {
                                auto current = selectionService->getPrimarySelection();
                                if (current.hasValue() && current->typeId == getTypeId<FileEntry>())
                                {
                                    auto* fe = static_cast<FileEntry*>(current->payload);
                                    stillSelected = (fe != nullptr) && (Mosaic::Path(fe->path).lexicallyNormal().string() == Mosaic::Path(target).lexicallyNormal().string());
                                }
                            }

                            if (!stillSelected)
                            {
                                dataService.closeResource(resourceId);
                                previewInfo.isLoading = false;
                                return;
                            }

                            currentDecoder = decoder;

                            // Populate metadata from decoded handle
                            buildOverviewForDataHandle(handle);

                            // Restore display info from original file
                            currentDisplayName = displayName;
                            currentIconPath = target;
                            currentIconIsDirectory = false;

                            // Create preview panel using providers for the decoded type
                            if (auto* viewService = tryGetService<UI::ViewService>())
                            {
                                auto providers = viewService->getRegistry().getPreviewProvidersForType(handle.getType().typeId);
                                if (!providers.isEmpty())
                                {
                                    auto panel = providers.front().create();
                                    if (panel && panel->load(handle))
                                    {
                                        previewInfo.panel = std::move(panel);
                                        previewInfo.type = "Embedded";
                                    }
                                }
                            }

                            dataService.closeResource(resourceId);

                            // Request expand next frame based on current content
                            deferredExpandRequested.store(true);
                            previewInfo.isLoading = false;
                        })
                        .detach();
                }
            }
        }
        else if (primary.typeId == getTypeId<FileEntry>())
        {
            // Already handled above; keep single path
        }
        else if (primary.typeId == getTypeId<Data::DataHandle>())
        {
            auto* handle = static_cast<Data::DataHandle*>(primary.payload);
            if (handle != nullptr)
            {
                currentDecoder = handle->getDecoder();
                buildOverviewForDataHandle(*handle);
                currentIsVolumeRoot = false;
                currentVolumeInfo = {};
                // Request preview provider lazily
                if (extensionService != nullptr)
                {
                    auto* viewService = tryGetService<UI::ViewService>();

                    if (viewService != nullptr)
                    {
                        auto const& reg = viewService->getRegistry();
                        auto providers = reg.getPreviewProvidersForType(handle->getType().typeId);
                        if (!providers.isEmpty())
                        {
                            auto panel = providers.front().create();

                            if (panel && panel->load(*handle))
                            {
                                previewInfo.panel = std::move(panel);
                                previewInfo.type = "Embedded";
                            }
                        }
                    }
                }
            }
        }

        applyNextSectionExpand = true;
    }

    void DetailsView::buildOverviewForFile(FileEntry const& file)
    {
        String displayName;
        if (file.isDirectory())
        {
            displayName = !file.name.isEmpty() ? file.name : Mosaic::Path(file.path).filename();
        }
        else
        {
            displayName = Mosaic::Path(file.path).filename();
        }

        infoTable.removeAll();
        {
            String path;
            bool const isVolume = (file.type == EntryType::Volume);
            if (isVolume)
            {
                path = file.path;
            }
            else
            {
                path = Path(file.path).parentPath().string();
            }

            infoTable.emplaceLast("Path", path);
        }

        if (!file.isDirectory())
        {
            String sizeStr = FileUtilities::formatFileSize(file.size) + " (" + FileUtilities::formatBytesWithSeparators(file.size) + " bytes)";
            infoTable.emplaceLast("Size", sizeStr);
        }

        if (file.modifiedTime.time_since_epoch().count() != 0)
        {
            infoTable.emplaceLast("Modified", FileUtilities::formatDateShort(file.modifiedTime));
        }

        if (file.createdTime.time_since_epoch().count() != 0)
        {
            infoTable.emplaceLast("Created", FileUtilities::formatDateShort(file.createdTime));
        }

        {
            auto const added = (file.createdTime.time_since_epoch().count() != 0) ? file.createdTime : file.accessedTime;
            if (added.time_since_epoch().count() != 0)
            {
                infoTable.emplaceLast("Added", FileUtilities::formatDateShort(added));
            }
        }

        if (!file.extension.isEmpty())
        {
            infoTable.emplaceLast("Extension", file.extension);
        }

        currentDisplayName = displayName;
        currentIconPath = file.path;
        currentIconIsDirectory = file.isDirectory();
        currentFallbackEmoji.removeAll();
    }

    void DetailsView::buildOverviewForDataHandle(Data::DataHandle const& handle)
    {
        String const location;
        if (false)
        {
            currentDisplayName = std::filesystem::path(location.stdString()).filename().string().c_str();
        }
        else if (false)
        {
            currentDisplayName = Mosaic::Path(location).stem();
        }

        currentIconPath.removeAll();
        currentIconIsDirectory = false;
        currentFallbackEmoji = "\xF0\x9F\x93\xB0";

        metadataRows.removeAll();
        TypeRegistry const& registry = TypeRegistry::get();
        TypeId const payloadType = handle.getType().typeId;
        TypeDescriptor const* typeDesc = registry.findType(payloadType);
        auto decoder = handle.getDecoder();
        void const* payload = decoder ? decoder->getData() : nullptr;

        if ((typeDesc != nullptr) && (payload != nullptr))
        {
            for (auto const& field : typeDesc->getAllFields())
            {
                if (!field.canRead())
                {
                    continue;
                }

                MetaRow row;
                row.key = prettyLabel(field.name);
                row.displayValue = stringifyFieldValue(registry, typeDesc, field, payload);
                row.valueTypeId = field.fieldTypeId;
                row.containerTypeId = field.fieldTypeId;
                row.field = &field;
                row.valuePtr = field.getRawPtr(payload);

                if (auto* desc = registry.findType(field.fieldTypeId))
                {
                    populateMetaRowFromTypeDescriptor(registry, desc, row.valuePtr, row);

                    if (!row.isOptional && !row.isMap && !row.isSet && !row.isVector)
                    {
                        if (desc->isClass() &&
                            (field.fieldTypeId != Mosaic::getTypeId<String>()) &&
                            !registry.isEnum(field.fieldTypeId))
                        {
                            row.isCompound = true;
                            row.compoundTypeId = field.fieldTypeId;
                            row.displayValue = desc->name;
                        }
                    }
                }

                metadataRows.emplaceLast(std::move(row));
            }

            for (auto const& prop : typeDesc->getAllProperties())
            {
                if (!prop.canRead())
                {
                    continue;
                }

                void const* valPtr = prop.getter(payload);
                TypeDescriptor const* propTypeDesc = registry.findType(prop.propertyTypeId);
                usize const propSize = propTypeDesc ? propTypeDesc->size : 0;
                MetaRow row;
                row.key = prettyLabel(prop.name);
                row.isProperty = true;
                row.ownerPayload = payload;
                row.prop = &prop;
                row.valueTypeId = prop.propertyTypeId;
                row.containerTypeId = prop.propertyTypeId;
                row.valuePtr = valPtr;

                if (propTypeDesc)
                {
                    populateMetaRowFromTypeDescriptor(registry, propTypeDesc, valPtr, row);

                    if (!row.isOptional && !row.isMap && !row.isSet && !row.isVector)
                    {
                        if (propTypeDesc->isClass() && !registry.isEnum(prop.propertyTypeId))
                        {
                            row.isCompound = true;
                            row.compoundTypeId = prop.propertyTypeId;
                            row.displayValue = propTypeDesc->name;
                        }
                        else
                        {
                            row.displayValue = stringifyValueByType(registry, prop.propertyTypeId, propSize, valPtr);
                        }
                    }
                }

                metadataRows.emplaceLast(std::move(row));
            }
        }
    }

    void DetailsView::registerViewSettings(UI::ViewSettings& settings)
    {
        settings.registerKey<bool>("sections/overviewOpen", true);
        settings.registerKey<bool>("sections/metadataOpen", true);
        settings.registerKey<bool>("sections/previewOpen", true);
    }

    void DetailsView::saveViewState(UI::ViewSettings const& settings) const
    {
        settings.set<bool>("sections/overviewOpen", overviewOpen);
        settings.set<bool>("sections/metadataOpen", metadataOpen);
        settings.set<bool>("sections/previewOpen", previewOpen);
    }

    void DetailsView::loadViewState(UI::ViewSettings const& settings)
    {
        overviewOpen = settings.tryGet<bool>("sections/overviewOpen", true);
        metadataOpen = settings.tryGet<bool>("sections/metadataOpen", true);
        previewOpen = settings.tryGet<bool>("sections/previewOpen", true);
    }

    void DetailsView::renderContent()
    {
        if (!hasSelection)
        {
            return;
        }

        ImGui::setNextItemOpen(overviewOpen ? true : false, ImGui::Cond::Once);

        if (ImGui::collapsingHeader("Overview"))
        {
            overviewOpen = true;
            renderOverview();
        }
        else
        {
            overviewOpen = false;
        }

        ImGui::setNextItemOpen(metadataOpen ? true : false, ImGui::Cond::Once);

        if (ImGui::collapsingHeader("Metadata"))
        {
            metadataOpen = true;
            renderMetadata();
        }
        else
        {
            metadataOpen = false;
        }

        ImGui::setNextItemOpen(previewOpen ? true : false, ImGui::Cond::Once);

        if (ImGui::collapsingHeader("Preview"))
        {
            previewOpen = true;
            if (previewInfo.panel)
            {
                ImVec2 avail = ImGui::getContentSize();
                String const bgStr = ExtensionSettings::get<String>("thumbnailBackground");
                UI::PreviewBackgroundMode bg = UI::PreviewBackgroundMode::Transparent;
                if (bgStr == "Filled")
                    bg = UI::PreviewBackgroundMode::Filled;
                else if (bgStr == "Checkered")
                    bg = UI::PreviewBackgroundMode::Checkered;
                else if (bgStr == "Slashed")
                    bg = UI::PreviewBackgroundMode::Slashed;
                previewInfo.panel->render(avail, UI::PreviewRenderMode::Preview, bg);
            }
            else
            {
                renderPreview();
            }
        }
        else
        {
            previewOpen = false;
        }
    }

    void DetailsView::renderOverview()
    {
        if (!currentDisplayName.isEmpty())
        {
            float const iconSize = 64.0f;

            ImVec2 const startPosLocal = ImGui::GetCursorPos();
            ImVec2 const startPosScreen = ImGui::GetCursorScreenPos();
            systemIconService->renderIcon(currentIconPath, startPosScreen, iconSize, SystemIconSize::ExtraLarge);

            float const titleScale = 1.25f;
            float const spacingX = ImGui::getStyle().ItemSpacing.x;
            float const textRegionWidth = std::max(0.0f, ImGui::getContentSize().x - iconSize - spacingX);

            ImVec2 textSize(0.0f, 0.0f);
            UI::withFontAndScale(
                UI::getBoldFont(),
                titleScale,
                [this, &textSize, textRegionWidth]()
                {
                    textSize = ImGui::measureText(currentDisplayName, false, textRegionWidth);
                });

            float const yOffset = std::max(0.0f, (iconSize - textSize.y) * 0.5f);
            ImGui::SetCursorPos(ImVec2(startPosLocal.x + iconSize + spacingX, startPosLocal.y + yOffset));

            UI::withFontAndScale(
                UI::getBoldFont(),
                titleScale,
                [this]()
                {
                    ImGui::textWrapped(currentDisplayName);
                });

            float const afterY = std::max(startPosLocal.y + iconSize + ImGui::getStyle().ItemSpacing.y, ImGui::GetCursorPosY());
            ImGui::SetCursorPos(ImVec2(startPosLocal.x, afterY));

            ImGui::separator();
        }

        if (currentIsVolumeRoot)
        {
            double const pct = currentVolumeInfo.getUsedPercentage();
            float const fraction = static_cast<float>(std::clamp(pct / 100.0, 0.0, 1.0));

            ImVec2 const avail = ImGui::getContentSize();
            float const height = std::max(14.0f, ImGui::GetTextLineHeight() * 0.9f);
            ImVec2 const pos = ImGui::GetCursorScreenPos();

            auto draw = ImGui::getWindowDrawContext();
            ImU32 const bg = ImGui::getColorU32(ImGui::Color::FrameBg);
            ImU32 const usedCol = ImGui::getColorU32(ImGui::Color::PlotHistogram);
            ImU32 const freeCol = ImGui::getColorU32(ImGui::Color::FrameBgHovered);

            float const usedW = avail.x * fraction;
            float const freeW = avail.x - usedW;

            // Background
            draw.addRectFilled(pos, ImVec2(pos.x + avail.x, pos.y + height), bg, height * 0.25f);

            // Used
            draw.addRectFilled(pos, ImVec2(pos.x + usedW, pos.y + height), usedCol, height * 0.25f);

            // Free overlay for subtle contrast
            draw.addRectFilled(ImVec2(pos.x + usedW, pos.y), ImVec2(pos.x + usedW + freeW, pos.y + height), freeCol, height * 0.25f);

            char label[64];
            std::snprintf(label, sizeof(label), "%.0f%% used", pct);
            ImVec2 const textSz = ImGui::measureText(label);
            ImVec2 const textPos = ImVec2(pos.x + (avail.x - textSz.x) * 0.5f, pos.y + (height - textSz.y) * 0.5f);
            draw.addText(textPos, ImGui::getColorU32(ImGui::Color::Text), label);

            ImGui::dummy(ImVec2(avail.x, height + ImGui::getStyle().ItemSpacing.y));
        }

        if (!infoTable.isEmpty())
        {
            ImGui::TableFlags flags = ImGui::TableFlags::SizingStretchProp |
                                      ImGui::TableFlags::RowBg |
                                      ImGui::TableFlags::BordersInnerV |
                                      ImGui::TableFlags::NoSavedSettings;
            if (ImGui::beginTable("Overview.Table", 2, flags))
            {
                ImGui::tableSetupColumn("Property", ImGui::TableColumnFlags::WidthFixed, 120.0f);
                ImGui::tableSetupColumn("Value", ImGui::TableColumnFlags::WidthStretch);

                for (auto const& kv : infoTable)
                {
                    ImGui::tableNextRow();
                    ImGui::tableSetColumnIndex(0);
                    String label = kv.first + ":";
                    ImGui::text(label);
                    ImGui::tableSetColumnIndex(1);
                    renderEllipsizedValue(kv.second);
                }

                ImGui::endTable();
            }
        }
    }

    void DetailsView::renderMetadata()
    {
        if (metadataRows.isEmpty() && previewInfo.metadata.isEmpty())
        {
            ImGui::text("No metadata available");
            return;
        }

        if (ImGui::beginTable(
                "Metadata.Table",
                2,
                ImGui::TableFlags::SizingStretchProp |
                    ImGui::TableFlags::RowBg |
                    ImGui::TableFlags::BordersInnerV | ImGui::TableFlags::NoSavedSettings))
        {
            ImGui::tableSetupColumn("Property");
            ImGui::tableSetupColumn("Value");
            ImGui::tableHeadersRow();

            int rowIndex = 0;

            for (auto const& kv : metadataRows)
            {
                ImGui::tableNextRow();
                ImGui::tableSetColumnIndex(0);
                ImGui::pushID(rowIndex);

                bool const isExpandable = ((kv.isVector && !kv.isOptional && !kv.isMap && !kv.isSet) || kv.isCompound) &&
                                          !(kv.isOptional && kv.vectorCount == 0);
                bool opened = false;
                if (isExpandable)
                {
                    opened = ImGui::treeNodeEx("##prop", ImGui::TreeNodeFlags::SpanFullWidth, kv.key);
                }
                else
                {
                    ImGui::treeNodeEx("##prop", ImGui::TreeNodeFlags::Leaf | ImGui::TreeNodeFlags::NoTreePushOnOpen | ImGui::TreeNodeFlags::SpanFullWidth, kv.key);
                }

                if (ImGui::isItemHovered(ImGui::HoveredFlags::DelayShort))
                {
                    String typeTip;
                    if (kv.isOptional)
                    {
                        String innerType = TypeRegistry::get().getTypeNameFromId(kv.vectorTypeId);
                        usize pos = innerType.findLastOf(':');
                        if (pos != String::noPosition)
                            innerType = innerType.substring(pos + 1);
                        typeTip = innerType + "?";
                    }
                    else
                    {
                        typeTip = TypeRegistry::get().getTypeNameFromId(kv.isVector ? kv.containerTypeId : kv.valueTypeId);
                    }

                    if (!typeTip.isEmpty())
                    {
                        ImGui::beginTooltip();
                        ImGui::text(typeTip);
                        ImGui::endTooltip();
                    }
                }

                if (ImGui::beginPopupContextItem("MetaPropCtx"))
                {
                    String rowText = kv.key + ": " + kv.displayValue;

                    if (ImGui::menuItem("Copy Row", UI::formatShortcut("C")))
                    {
                        if (auto* service = MOSAIC_SERVICE(SystemService))
                        {
                            service->copyToClipboard(rowText);
                        }
                    }

                    if (ImGui::menuItem("📋 Copy All"))
                    {
                        String out;
                        for (auto const& all : metadataRows)
                        {
                            if (!out.isEmpty())
                                out += "\n";
                            out += all.key + ": " + all.displayValue;
                        }
                        for (auto const& pm : previewInfo.metadata)
                        {
                            if (!out.isEmpty())
                                out += "\n";
                            out += pm.first + ": " + pm.second;
                        }
                        if (auto* service = MOSAIC_SERVICE(SystemService))
                        {
                            service->copyToClipboard(out);
                        }
                    }
                    ImGui::endPopup();
                }

                ImGui::tableSetColumnIndex(1);
                renderEllipsizedValue(kv.displayValue);

                if (ImGui::beginPopupContextItem("MetaValueCtx"))
                {
                    if (ImGui::menuItem("Copy Value", UI::formatShortcut("C")))
                    {
                        if (auto* service = MOSAIC_SERVICE(SystemService))
                        {
                            service->copyToClipboard(kv.displayValue);
                        }
                    }

                    if (ImGui::menuItem("📋 Copy All"))
                    {
                        String out;
                        for (auto const& all : metadataRows)
                        {
                            if (!out.isEmpty())
                                out += "\n";
                            out += all.key + ": " + all.displayValue;
                        }

                        for (auto const& pm : previewInfo.metadata)
                        {
                            if (!out.isEmpty())
                                out += "\n";
                            out += pm.first + ": " + pm.second;
                        }

                        if (auto* service = MOSAIC_SERVICE(SystemService))
                        {
                            service->copyToClipboard(out);
                        }
                    }
                    ImGui::endPopup();
                }

                if (isExpandable && opened)
                {
                    auto& reg = TypeRegistry::get();

                    if (kv.isVector)
                    {
                        int const pageSize = ExtensionSettings::get<int>("ui/vectorPreviewPageSize");
                        usize const base = pageSize > 0 ? static_cast<usize>(pageSize) : 100;
                        usize& visible = vectorVisibleCount[kv.containerPtr ? kv.containerPtr : &kv];

                        if (visible == 0)
                        {
                            visible = std::min(base, kv.vectorCount);
                        }

                        usize const countToShow = std::min(visible, kv.vectorCount);
                        auto* elemDesc = reg.findType(kv.vectorTypeId);
                        usize const elemSize = elemDesc != nullptr ? elemDesc->size : 0;

                        TypeId const containerTypeId = kv.prop ? kv.prop->propertyTypeId : (kv.field ? kv.field->fieldTypeId : TypeId::Invalid);
                        auto* containerDesc = reg.findType(containerTypeId);

                        if (containerDesc == nullptr)
                        {
                            ImGui::TreePop();
                            continue;
                        }

                        for (usize i = 0; i < countToShow; ++i)
                        {
                            void const* elemPtr = containerDesc->getVectorElementPointer(kv.containerPtr, i);

                            if (elemPtr == nullptr)
                            {
                                continue;
                            }

                            String elemKey = "[" + StringUtilities::toString(i) + "]";

                            if (elemDesc != nullptr && elemDesc->isClass() && !reg.isEnum(kv.vectorTypeId))
                            {
                                ImGui::tableNextRow();
                                ImGui::tableSetColumnIndex(0);
                                ImGui::pushID(static_cast<int>(i));
                                bool childOpen = ImGui::treeNodeEx("##elem", ImGui::TreeNodeFlags::SpanFullWidth, elemKey);
                                ImGui::tableSetColumnIndex(1);
                                ImGui::text(elemDesc->name);
                                if (childOpen)
                                {
                                    renderCompound(reg, elemDesc, elemPtr, rowIndex, 1);
                                    ImGui::TreePop();
                                }
                                ImGui::popID();
                            }
                            else
                            {
                                String elemVal = stringifyValueByType(reg, kv.vectorTypeId, elemSize, elemPtr);
                                ImGui::tableNextRow();
                                ImGui::tableSetColumnIndex(0);
                                ImGui::pushID(static_cast<int>(i));
                                ImGui::treeNodeEx("##elem", ImGui::TreeNodeFlags::Leaf | ImGui::TreeNodeFlags::NoTreePushOnOpen | ImGui::TreeNodeFlags::SpanFullWidth, elemKey);
                                ImGui::tableSetColumnIndex(1);
                                renderEllipsizedValue(elemVal);
                                ImGui::popID();
                            }
                        }

                        if (kv.vectorCount > countToShow)
                        {
                            ImGui::tableNextRow();
                            ImGui::tableSetColumnIndex(0);
                            ImGui::pushID("more");
                            ImGui::pushStyleColor(ImGui::Color::Text, ImVec4(0.2f, 0.5f, 1.0f, 1.0f));

                            if (ImGui::SmallButton("Show more"))
                            {
                                visible = std::min(visible + base, kv.vectorCount);
                            }
                            ImGui::popStyleColor();
                            ImGui::popID();
                            ImGui::tableSetColumnIndex(1);
                        }
                    }
                    else if (kv.isCompound)
                    {
                        auto* cdesc = reg.findType(kv.compoundTypeId);
                        if (cdesc)
                        {
                            renderCompound(reg, cdesc, kv.valuePtr, rowIndex, 1);
                        }
                    }
                    ImGui::TreePop();
                }

                ImGui::popID();
                ++rowIndex;
            }

            for (auto const& kv : previewInfo.metadata)
            {
                ImGui::tableNextRow();
                ImGui::tableSetColumnIndex(0);
                ImGui::pushID(rowIndex);
                ImGui::TreeNodeFlags nodeFlags = ImGui::TreeNodeFlags::Leaf | ImGui::TreeNodeFlags::NoTreePushOnOpen | ImGui::TreeNodeFlags::SpanFullWidth;
                ImGui::treeNodeEx("##prop", nodeFlags, kv.first);
                ImGui::tableSetColumnIndex(1);
                ImGui::text(kv.second);
                ImGui::popID();
                ++rowIndex;
            }

            ImGui::endTable();
        }
    }

    void DetailsView::renderFieldOrPropertyRow(
        TypeRegistry const& registry,
        TypeDescriptor const* /*ownerType*/,
        void const* /*instancePtr*/,
        String const& name,
        TypeId typeId,
        void const* valuePtr,
        int& rowIndex,
        bool /*isProperty*/)
    {
        ImGui::tableNextRow();
        ImGui::tableSetColumnIndex(0);
        ImGui::pushID(rowIndex);

        MetaRow row;
        row.key = prettyLabel(name);
        row.valueTypeId = typeId;
        row.containerTypeId = typeId;
        row.valuePtr = valuePtr;

        auto* fdesc = registry.findType(typeId);
        if (fdesc)
        {
            populateMetaRowFromTypeDescriptor(registry, fdesc, row.valuePtr, row);
        }

        bool const isString = (typeId == Mosaic::getTypeId<String>());
        bool isExpandable = ((row.isVector && !row.isOptional && !row.isMap && !row.isSet) || row.isCompound) &&
                            !(row.isOptional && row.vectorCount == 0);
        bool open = false;

        if (isExpandable)
        {
            open = ImGui::treeNodeEx("##prop", ImGui::TreeNodeFlags::SpanFullWidth, row.key);
        }
        else
        {
            ImGui::treeNodeEx("##prop", ImGui::TreeNodeFlags::Leaf | ImGui::TreeNodeFlags::NoTreePushOnOpen | ImGui::TreeNodeFlags::SpanFullWidth, row.key);
        }

        if (ImGui::isItemHovered(ImGui::HoveredFlags::DelayShort))
        {
            String typeTip;
            if (row.isOptional && fdesc)
            {
                String innerType = registry.getTypeNameFromId(row.vectorTypeId);
                typeTip = innerType + "?";
            }
            else
            {
                typeTip = registry.getTypeNameFromId(typeId);
            }

            if (!typeTip.isEmpty())
            {
                ImGui::beginTooltip();
                ImGui::text(typeTip);
                ImGui::endTooltip();
            }
        }

        ImGui::tableSetColumnIndex(1);

        if (row.isOptional || row.isMap || row.isSet)
        {
            ImGui::text(row.displayValue);
        }
        else if (row.isVector)
        {
            ImGui::text(row.displayValue);
        }
        else if (fdesc && fdesc->isClass() && !registry.isEnum(typeId) && !isString)
        {
            ImGui::text(fdesc->name);
        }
        else
        {
            String val = stringifyValueByType(registry, typeId, fdesc ? fdesc->size : 0, valuePtr);
            renderEllipsizedValue(val);
        }

        if (open)
        {
            if (row.isVector)
            {
                usize const maxShow = 100;
                usize const countToShow = std::min(row.vectorCount, maxShow);
                auto* elemDesc = registry.findType(row.vectorTypeId);
                usize const elemSize = elemDesc ? elemDesc->size : 0;

                for (usize i = 0; i < countToShow; ++i)
                {
                    void const* elemPtr = fdesc->getVectorElementPointer(row.containerPtr, i);

                    if (elemPtr == nullptr)
                    {
                        continue;
                    }

                    String elemKey = "[" + StringUtilities::toString(i) + "]";
                    ImGui::tableNextRow();
                    ImGui::tableSetColumnIndex(0);
                    ImGui::pushID(static_cast<int>(i));
                    if (elemDesc && elemDesc->isClass() && !registry.isEnum(elemDesc->typeId))
                    {
                        bool childOpen = ImGui::treeNodeEx("##elem", ImGui::TreeNodeFlags::SpanFullWidth, elemKey);
                        ImGui::tableSetColumnIndex(1);
                        ImGui::text(elemDesc->name);

                        if (childOpen)
                        {
                            renderCompound(registry, elemDesc, elemPtr, rowIndex, 1);
                            ImGui::TreePop();
                        }
                    }
                    else
                    {
                        ImGui::treeNodeEx("##elem", ImGui::TreeNodeFlags::Leaf | ImGui::TreeNodeFlags::NoTreePushOnOpen | ImGui::TreeNodeFlags::SpanFullWidth, elemKey);
                        ImGui::tableSetColumnIndex(1);
                        String elemVal = stringifyValueByType(registry, row.vectorTypeId, elemSize, elemPtr);
                        renderEllipsizedValue(elemVal);
                    }
                    ImGui::popID();
                }

                if (row.vectorCount > maxShow)
                {
                    ImGui::tableNextRow();
                    ImGui::tableSetColumnIndex(0);
                    ImGui::pushID("more");
                    ImGui::treeNodeEx("##more", ImGui::TreeNodeFlags::Leaf | ImGui::TreeNodeFlags::NoTreePushOnOpen | ImGui::TreeNodeFlags::SpanFullWidth, "…");
                    ImGui::tableSetColumnIndex(1);
                    ImGui::text("(more)");
                    ImGui::popID();
                }
                ImGui::TreePop();
            }
            else if (row.isCompound)
            {
                auto* cdesc = registry.findType(row.compoundTypeId);
                if (cdesc)
                {
                    renderCompound(registry, cdesc, row.valuePtr, rowIndex, 1);
                }
                ImGui::TreePop();
            }
            else if (fdesc && fdesc->isClass() && !registry.isEnum(typeId) && !isString)
            {
                renderCompound(registry, fdesc, valuePtr, rowIndex, 1);
                ImGui::TreePop();
            }
        }

        ImGui::popID();
        ++rowIndex;
    }

    String DetailsView::stringifyFieldValue(
        TypeRegistry const& registry,
        TypeDescriptor const* /*typeDesc*/,
        FieldDescriptor const& field,
        void const* payload) const
    {
        if (payload == nullptr)
        {
            return "";
        }

        // Check for custom toString converter first
        auto const descriptor = registry.findType(field.fieldTypeId);
        if (descriptor && descriptor->toStringConverter)
        {
            void const* fieldPtr = field.getRawPtr(const_cast<void*>(payload));
            return descriptor->toStringConverter(fieldPtr);
        }

        // Handle enums
        if (registry.isEnum(field.fieldTypeId))
        {
            int64 raw = 0;
            std::memcpy(&raw, field.getRawPtr(const_cast<void*>(payload)), std::min(sizeof(raw), field.size));
            return registry.enumValueToString(field.fieldTypeId, raw);
        }

        // Strings
        if (field.fieldTypeId == Mosaic::getTypeId<String>())
        {
            auto const s = field.getPtr<String>(payload);
            return (s != nullptr) ? *s : String();
        }

        // Booleans
        if (field.size == sizeof(bool))
        {
            bool const* b = field.getPtr<bool>(payload);
            return (b != nullptr) && (*b) ? "true" : "false";
        }

        if (field.fieldTypeId == Mosaic::getTypeId<int32>() || field.size == sizeof(int32))
        {
            auto const v = field.getPtr<int32>(payload);
            return (v != nullptr) ? StringUtilities::toString(*v) : String();
        }

        if (field.fieldTypeId == Mosaic::getTypeId<uint32>() || field.size == sizeof(uint32))
        {
            auto const v = field.getPtr<uint32>(payload);
            return (v != nullptr) ? StringUtilities::toString(*v) : String();
        }

        if (field.fieldTypeId == Mosaic::getTypeId<int64>() || field.size == sizeof(int64))
        {
            auto const v = field.getPtr<int64>(payload);
            return (v != nullptr) ? StringUtilities::toString(*v) : String();
        }

        if (field.fieldTypeId == Mosaic::getTypeId<uint64>() || field.size == sizeof(uint64))
        {
            auto const v = field.getPtr<uint64>(payload);
            return (v != nullptr) ? StringUtilities::toString(*v) : String();
        }

        if (field.fieldTypeId == Mosaic::getTypeId<long>())
        {
            auto const v = field.getPtr<long>(payload);
            return (v != nullptr) ? StringUtilities::toString(*v) : String();
        }

        if (field.fieldTypeId == Mosaic::getTypeId<unsigned long>())
        {
            auto const v = field.getPtr<unsigned long>(payload);
            return (v != nullptr) ? StringUtilities::toString(*v) : String();
        }

        if (field.fieldTypeId == Mosaic::getTypeId<short>())
        {
            auto const v = field.getPtr<short>(payload);
            return (v != nullptr) ? StringUtilities::toString(*v) : String();
        }

        if (field.fieldTypeId == Mosaic::getTypeId<unsigned short>())
        {
            auto const v = field.getPtr<unsigned short>(payload);
            return (v != nullptr) ? StringUtilities::toString(*v) : String();
        }

        if (field.fieldTypeId == Mosaic::getTypeId<char>())
        {
            auto const v = field.getPtr<char>(payload);
            return (v != nullptr) ? StringUtilities::toString(static_cast<int>(*v)) : String();
        }

        if (field.fieldTypeId == Mosaic::getTypeId<unsigned char>())
        {
            auto const v = field.getPtr<unsigned char>(payload);
            return (v != nullptr) ? StringUtilities::toString(static_cast<unsigned int>(*v)) : String();
        }

        if (field.fieldTypeId == Mosaic::getTypeId<float>() || field.size == sizeof(float))
        {
            auto const v = field.getPtr<float>(payload);
            return (v != nullptr) ? StringUtilities::toString(*v) : String();
        }

        if (field.fieldTypeId == Mosaic::getTypeId<double>() || field.size == sizeof(double))
        {
            auto const v = field.getPtr<double>(payload);
            return (v != nullptr) ? StringUtilities::toString(*v) : String();
        }

        // Fallback: hex-dump up to 16 bytes
        char const* bytes = static_cast<char const*>(field.getRawPtr(payload));
        if (bytes == nullptr)
        {
            return {};
        }
        usize const n = std::min<usize>(field.size, 16);
        String out;
        char buf[4];

        for (usize i = 0; i < n; ++i)
        {
            std::snprintf(buf, sizeof(buf), "%02X", static_cast<unsigned char>(bytes[i]));
            out += buf;
            if (i + 1 < n)
                out += ' ';
        }

        if (field.size > n)
        {
            out += " …";
        }

        return out;
    }

    String DetailsView::stringifyValueByType(
        TypeRegistry const& registry,
        TypeId typeId,
        usize valueSize,
        void const* valuePtr) const
    {
        if (valuePtr == nullptr)
        {
            return {};
        }

        // Check for custom toString converter first
        auto const descriptor = registry.findType(typeId);
        if (descriptor != nullptr && descriptor->toStringConverter)
        {
            return descriptor->toStringConverter(valuePtr);
        }

        if (registry.isEnum(typeId))
        {
            int64 raw = 0;
            std::memcpy(&raw, valuePtr, std::min(sizeof(raw), valueSize));
            return registry.enumValueToString(typeId, raw);
        }

        // Fallback for common primitives based on size
        // Use both type id and size to avoid conflicting case sizes (e.g., int32 vs float)
        if (typeId == Mosaic::getTypeId<bool>())
        {
            bool b = *static_cast<bool const*>(valuePtr);
            return b ? "true" : "false";
        }

        if (typeId == Mosaic::getTypeId<int32>())
        {
            int32 v = *static_cast<int32 const*>(valuePtr);
            return StringUtilities::toString(v);
        }

        if (typeId == Mosaic::getTypeId<uint32>())
        {
            uint32 v = *static_cast<uint32 const*>(valuePtr);
            return StringUtilities::toString(v);
        }

        if (typeId == Mosaic::getTypeId<int64>())
        {
            int64 v = *static_cast<int64 const*>(valuePtr);
            return StringUtilities::toString(v);
        }

        if (typeId == Mosaic::getTypeId<uint64>())
        {
            uint64 v = *static_cast<uint64 const*>(valuePtr);
            return StringUtilities::toString(v);
        }

        if (typeId == Mosaic::getTypeId<unsigned long>())
        {
            unsigned long v = *static_cast<unsigned long const*>(valuePtr);
            return StringUtilities::toString(v);
        }

        if (typeId == Mosaic::getTypeId<long>())
        {
            long v = *static_cast<long const*>(valuePtr);
            return StringUtilities::toString(v);
        }

        if (typeId == Mosaic::getTypeId<unsigned short>())
        {
            unsigned short v = *static_cast<unsigned short const*>(valuePtr);
            return StringUtilities::toString(v);
        }

        if (typeId == Mosaic::getTypeId<short>())
        {
            short v = *static_cast<short const*>(valuePtr);
            return StringUtilities::toString(v);
        }

        if (typeId == Mosaic::getTypeId<float>())
        {
            float v = *static_cast<float const*>(valuePtr);
            return StringUtilities::toString(v);
        }

        if (typeId == Mosaic::getTypeId<double>())
        {
            double v = *static_cast<double const*>(valuePtr);
            return StringUtilities::toString(v);
        }

        // Strings
        if (typeId == Mosaic::getTypeId<String>())
        {
            return *static_cast<String const*>(valuePtr);
        }

        // Fallback short hex for unknown POD
        usize const n = std::min<usize>(valueSize, 16);
        String out;
        char buf[4];
        auto const bytes = static_cast<unsigned char const*>(valuePtr);

        for (usize i = 0; i < n; ++i)
        {
            std::snprintf(buf, sizeof(buf), "%02X", bytes[i]);
            out += buf;
            if (i + 1 < n)
                out += ' ';
        }

        if (valueSize > n)
            out += " …";
        return out;
    }

    void DetailsView::renderPreview()
    {
        if (previewInfo.isLoading)
        {
            ImGui::text("Loading preview...");
            return;
        }

        if (previewInfo.hasError)
        {
            ImGui::textColored(ImVec4(1, 0, 0, 1), previewInfo.errorMessage);
            return;
        }

        if (currentIsVolumeRoot)
        {
            ImVec2 const avail = ImGui::getContentSize();
            float const chartDiameter = std::max(160.0f, std::min(avail.x, std::max(160.0f, avail.y * 0.6f)));
            ImVec2 const pos = ImGui::GetCursorScreenPos();

            double const total = static_cast<double>(currentVolumeInfo.totalSize);
            double const usedBytes = (currentVolumeInfo.usedSize > 0)
                                       ? static_cast<double>(currentVolumeInfo.usedSize)
                                       : (total >= static_cast<double>(currentVolumeInfo.freeSize)
                                              ? (total - static_cast<double>(currentVolumeInfo.freeSize))
                                              : 0.0);
            double const freeBytes = static_cast<double>(currentVolumeInfo.freeSize);
            double const usedFrac = (total > 0.0) ? (usedBytes / total) : 0.0;

            auto draw = ImGui::getWindowDrawContext();
            ImVec2 const center(pos.x + (avail.x * 0.5f), pos.y + chartDiameter * 0.5f);
            float const radius = std::max(8.0f, (chartDiameter * 0.5f) - 8.0f);

            ImU32 const colUsed = ImGui::getColorU32(ImGui::Color::PlotHistogram);
            ImU32 const colFree = ImGui::getColorU32(ImGui::Color::FrameBgHovered);
            ImU32 const colBorder = ImGui::getColorU32(ImGui::Color::Border);

            draw.addCircleFilled(center, radius, colFree);

            float const startAngle = -IM_PI * 0.5f;
            float const endAngle = startAngle + static_cast<float>(usedFrac) * 2.0f * IM_PI;
            int const segments = std::max(6, static_cast<int>(64 * usedFrac));
            Vector<ImVec2> points;
            points.reserve(static_cast<usize>(segments) + static_cast<usize>(2));
            points.append(center);

            for (int i = 0; i <= segments; ++i)
            {
                float const t = static_cast<float>(i) / static_cast<float>(segments);
                float const a = startAngle + t * (endAngle - startAngle);
                points.emplaceLast(center.x + std::cos(a) * radius, center.y + std::sin(a) * radius);
            }

            if (!points.isEmpty())
            {
                draw.addConvexPolyFilled(points, colUsed);
            }

            draw.addCircle(center, radius, colBorder, 64, 1.0f);

            ImGui::invisibleButton("##disk-usage-preview", ImVec2(avail.x, chartDiameter));

            ImVec2 const labelStart = ImGui::GetCursorScreenPos();
            float y = labelStart.y;
            float const box = 10.0f;
            float const line = ImGui::GetTextLineHeight();

            String usedStr = std::format("Used: {} ({:.0f}%)", FileUtilities::formatFileSize(static_cast<uint64>(usedBytes)), usedFrac * 100.0);
            String freeStr = std::format("Free: {}", FileUtilities::formatFileSize(static_cast<uint64>(freeBytes)));
            String totalStr = std::format("Total: {}", FileUtilities::formatFileSize(static_cast<uint64>(total)));

            float const usedWidth = box + 6.0f + ImGui::measureText(usedStr).x;
            float const freeWidth = box + 6.0f + ImGui::measureText(freeStr).x;
            float const totalWidth = box + 6.0f + ImGui::measureText(totalStr).x;
            float const maxWidth = std::max(usedWidth, std::max(freeWidth, totalWidth));
            float const baseX = pos.x + (avail.x - maxWidth) * 0.5f;

            draw.addRectFilled(ImVec2(baseX, y + 2), ImVec2(baseX + box, y + 2 + box), colUsed, 2.0f);
            ImGui::setCursorScreenPos(ImVec2(baseX + box + 6.0f, y));
            ImGui::text(usedStr);
            y += line + 4.0f;

            draw.addRectFilled(ImVec2(baseX, y + 2), ImVec2(baseX + box, y + 2 + box), colFree, 2.0f);
            ImGui::setCursorScreenPos(ImVec2(baseX + box + 6.0f, y));
            ImGui::text(freeStr);
            y += line + 4.0f;

            ImGui::setCursorScreenPos(ImVec2(baseX + box + 6.0f, y));
            ImGui::text(totalStr);

            return;
        }

        ImGui::text("No preview available");
    }

    void DetailsView::renderEllipsizedValue(String const& text)
    {
        float avail = ImGui::getContentSize().x;
        String oneLine;
        oneLine.reserve(text.getCount());
        for (char c : text)
        {
            if (c == '\r')
                continue;
            if (c == '\n' || c == '\t')
                c = ' ';
            if (!oneLine.isEmpty() && oneLine.back() == ' ' && c == ' ')
                continue;
            oneLine.append(c);
        }

        if (avail <= 0.0f)
        {
            ImGui::text(oneLine);
            return;
        }

        char const* begin = oneLine.asPointer();
        char const* end = begin + oneLine.getCount();
        ImVec2 full = ImGui::measureText(StringView(begin, static_cast<usize>(end - begin)), false);
        String out;

        if (full.x <= avail)
        {
            out = StringView(begin, static_cast<usize>(end - begin));
        }
        else
        {
            char const* ell = "…";
            ImVec2 ellSize = ImGui::measureText(StringView(ell, 3), false);
            float target = avail - ellSize.x;
            if (target < 0.0f)
                target = 0.0f;
            int lo = 0;
            int hi = static_cast<int>(oneLine.getCount());
            int best = 0;
            while (lo <= hi)
            {
                int mid = (lo + hi) / 2;
                ImVec2 sz = ImGui::measureText(StringView(begin, static_cast<usize>(mid)), false);
                if (sz.x <= target)
                {
                    best = mid;
                    lo = mid + 1;
                }
                else
                {
                    hi = mid - 1;
                }
            }
            out = StringView(begin, static_cast<usize>(best));
            out += ell;
        }

        ImGui::text(out);
        if (ImGui::isItemHovered(ImGui::HoveredFlags::DelayShort))
        {
            usize const maxChars = 1200;
            int const maxLines = 24;
            String tip;
            tip.reserve(std::min(text.getCount(), maxChars));
            int lines = 1;

            for (usize i = 0; i < text.getCount() && tip.getCount() < maxChars; ++i)
            {
                char c = text[i];
                tip.append(c);
                if (c == '\n')
                {
                    lines++;

                    if (lines >= maxLines)
                        break;
                }
            }

            if (tip.getCount() < text.getCount())
            {
                tip += "…";
            }
            ImGui::beginTooltip();
            ImGui::text(tip);
            ImGui::endTooltip();
        }
    }

    void DetailsView::renderInfoRow(String const& label, String const& value)
    {
        ImGui::textFormat("{}:", label);
        ImGui::sameLine();
        renderEllipsizedValue(value);
    }

    void DetailsView::populateMetaRowFromTypeDescriptor(
        TypeRegistry const& registry,
        TypeDescriptor const* desc,
        void const* valuePtr,
        MetaRow& row)
    {
        if (!desc)
        {
            return;
        }

        if (desc->typeId == Mosaic::getTypeId<String>())
        {
            return;
        }

        if (desc->isOptional())
        {
            row.isOptional = true;
            row.vectorTypeId = desc->vectorElementTypeId;
            row.containerPtr = valuePtr;
            row.vectorCount = desc->getVectorSize(valuePtr);

            String elemName = registry.getTypeNameFromId(row.vectorTypeId);
            usize pos = elemName.findLastOf(':');
            if (pos != String::noPosition)
                elemName = elemName.substring(pos + 1);

            if (row.vectorCount == 0)
            {
                row.displayValue = "nil";
            }
            else
            {
                void const* innerValuePtr = desc->getVectorElementPointer(row.containerPtr, 0);

                if (auto* innerDesc = registry.findType(row.vectorTypeId))
                {
                    if (innerDesc->isClass() &&
                        (row.vectorTypeId != Mosaic::getTypeId<String>()) &&
                        !registry.isEnum(row.vectorTypeId))
                    {
                        row.isCompound = true;
                        row.compoundTypeId = row.vectorTypeId;
                        row.valuePtr = innerValuePtr;
                        row.displayValue = innerDesc->name;
                    }
                    else
                    {
                        row.displayValue = stringifyValueByType(registry, row.vectorTypeId, 0, innerValuePtr);
                    }
                }
                else
                {
                    row.displayValue = stringifyValueByType(registry, row.vectorTypeId, 0, innerValuePtr);
                }
            }
        }
        else if (desc->isMap() || desc->isSet())
        {
            row.isMap = desc->isMap();
            row.isSet = desc->isSet();
            row.containerPtr = valuePtr;

            if (auto* getCountProp = desc->findProperty("getCount"))
            {
                if (getCountProp->getter)
                {
                    void const* countPtr = getCountProp->getter(valuePtr);
                    if (countPtr)
                    {
                        row.vectorCount = *static_cast<usize const*>(countPtr);
                    }
                }
            }

            row.displayValue = desc->name + " {" + StringUtilities::toString(row.vectorCount) + "}";
        }
        else if (desc->isVector())
        {
            row.isVector = true;
            row.vectorTypeId = desc->vectorElementTypeId;
            row.containerPtr = valuePtr;
            row.vectorCount = desc->getVectorSize(valuePtr);

            String elemName = registry.getTypeNameFromId(row.vectorTypeId);
            usize pos = elemName.findLastOf(':');
            if (pos != String::noPosition)
                elemName = elemName.substring(pos + 1);

            row.displayValue = elemName + "[" + StringUtilities::toString(row.vectorCount) + "]";
        }
    }

    void DetailsView::renderCompound(
        TypeRegistry const& registry,
        TypeDescriptor const* typeDesc,
        void const* instancePtr,
        int& rowIndex,
        int /*depth*/)
    {
        if (!typeDesc || !instancePtr)
        {
            return;
        }

        for (auto const& field : typeDesc->getAllFields())
        {
            if (!field.canRead())
            {
                continue;
            }

            renderFieldOrPropertyRow(registry, typeDesc, instancePtr, field.name, field.fieldTypeId, field.getRawPtr(instancePtr), rowIndex, false);
        }

        for (auto const& prop : typeDesc->getAllProperties())
        {
            if (!prop.canRead())
            {
                continue;
            }

            renderFieldOrPropertyRow(registry, typeDesc, instancePtr, prop.name, prop.propertyTypeId, prop.getter(instancePtr), rowIndex, true);
        }
    }
}
