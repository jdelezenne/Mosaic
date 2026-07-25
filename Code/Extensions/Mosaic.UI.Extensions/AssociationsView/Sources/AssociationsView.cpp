#include "AssociationsView.hpp"

#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Core/TypeInfo/TypeInfo.hpp"
#include "Mosaic/Providers/DataProvider.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/ViewService.hpp"

namespace Mosaic::UI
{
    static String sanitizeExt(String extension)
    {
        if (!extension.isEmpty() && extension[0] == '.')
        {
            extension.removeRange(0, 1);
        }
        return StringUtilities::toLower(extension);
    }

    AssociationsView::AssociationsView(SettingsService* settingsService, Data::DataService* ds)
        : ToolView(UI::ViewLayoutFlags::ToolBar)
        , settings(settingsService)
        , dataService(ds)
    {
    }

    bool AssociationsView::initialize()
    {
        registerSearchBox(&searchBox);
        rebuildIndex();
        return true;
    }

    void AssociationsView::rebuildIndex()
    {
        extensionToDecoders.removeAll();
        extensionToEncoders.removeAll();
        decoderOwnerId.removeAll();
        if (dataService == nullptr)
        {
            return;
        }

        auto* providerService = tryGetService<ProviderService>();
        if (providerService == nullptr)
        {
            return;
        }

        extensionToDecoders.removeAll();
        for (Provider* provider : providerService->getAllProviders())
        {
            auto* dataProvider = dynamic_cast<DataProvider*>(provider);
            if (dataProvider == nullptr)
            {
                continue;
            }

            // Resolve owning extension UUID for this provider, if available
            auto ownerIdOpt = tryGetService<ProviderService>()->getProviderExtensionId(provider);

            for (auto const& info : dataProvider->getDecoders())
            {
                if (ownerIdOpt.hasValue())
                {
                    decoderOwnerId[info.id] = ownerIdOpt.getValue();
                }
                for (auto const& t : info.types)
                {
                    String fileExtension = StringUtilities::toLower(t.extension.getExtension());
                    extensionToDecoders[fileExtension].append(DecoderRow{
                        .decoderId = info.id,
                        .types = Vector<Data::DataType>{t},
                    });
                }
            }

            for (auto const& info : dataProvider->getEncoders())
            {
                for (auto const& t : info.types)
                {
                    String fileExtension = StringUtilities::toLower(t.extension.getExtension());
                    extensionToEncoders[fileExtension].append(EncoderRow{
                        .encoderId = info.id,
                        .type = t,
                    });
                }
            }
        }
    }

    String AssociationsView::getPreferredFor(String const& extension) const
    {
        if (settings == nullptr)
        {
            return {};
        }

        String const ext = sanitizeExt(extension);

        auto const json = settings->get<nlohmann::json>("data/associations/decoders");
        if (json.is_object() && json.contains(std::string(ext)))
        {
            return json[std::string(ext)].get<std::string>();
        }

        return {};
    }

    void AssociationsView::setPreferredFor(String const& extension, StringView decoderId) const
    {
        if (settings == nullptr)
        {
            return;
        }

        String const ext = sanitizeExt(extension);

        auto json = settings->get<nlohmann::json>("data/associations/decoders");
        if (!json.is_object())
        {
            json = nlohmann::json::object();
        }

        if (decoderId.isEmpty())
        {
            json.erase(std::string(ext));
        }
        else
        {
            json[std::string(ext)] = std::string(String(decoderId));
        }

        settings->set("data/associations/decoders", json);
    }

    void AssociationsView::renderToolBar()
    {
        if (ImGui::beginChild("AssociationsToolbarRaw", ImVec2(0, ImGui::GetFrameHeight() * 2.0f), ImGui::ChildFlags::None, ImGui::WindowFlags::NoScrollbar | ImGui::WindowFlags::NoScrollWithMouse))
        {
            searchBox.render("##filter", filter, "Filter extensions or decoders", 260.0f);
            ImGui::sameLine();

            ImGui::setNextItemWidth(200.0f);
            static char const* kModes[] = {"By Extension", "By Data Type"};
            int current = groupMode;

            if (ImGui::beginCombo("##group", kModes[current]))
            {
                for (int i = 0; i < 2; ++i)
                {
                    bool selected = (i == current);

                    if (ImGui::selectable(kModes[i], selected))
                    {
                        groupMode = i;
                    }
                }

                ImGui::endCombo();
            }

            ImGui::sameLine();

            if (ImGui::button("Reset Associations"))
            {
                if (settings != nullptr)
                {
                    settings->reset("data/associations/decoders");
                    settings->reset("data/associations/encoders");
                    settings->reset("data/associations/documents");
                }
            }
        }

        ImGui::endChild();
    }

    void AssociationsView::renderContent()
    {
        if (groupMode == 1)
        {
            renderGroupedByType();
            return;
        }

        if (!ImGui::beginTable("AssociationsTable", 5, ImGui::TableFlags::RowBg | ImGui::TableFlags::BordersOuter | ImGui::TableFlags::Resizable))
        {
            return;
        }
        ImGui::tableSetupColumn("Extension", ImGui::TableColumnFlags::WidthFixed, 160.0f);
        ImGui::tableSetupColumn("Type", ImGui::TableColumnFlags::WidthFixed, 220.0f);
        ImGui::tableSetupColumn("Decoders", ImGui::TableColumnFlags::WidthStretch, 1.0f);
        ImGui::tableSetupColumn("Encoders", ImGui::TableColumnFlags::WidthStretch, 1.0f);
        ImGui::tableSetupColumn("Documents", ImGui::TableColumnFlags::WidthStretch, 1.0f);
        ImGui::tableHeadersRow();

        Vector<String> keys;
        keys.reserve(extensionToDecoders.getCount());
        for (auto const& [k, _] : extensionToDecoders)
        {
            keys.append(k);
        }
        std::sort(keys.begin(), keys.end());

        for (auto const& extension : keys)
        {
            bool rowHovered = false;
            // Build type string for this extension (unique short type names)
            Vector<String> typeNames;
            String tooltip;
            {
                HashSet<String> uniq;
                HashSet<Mosaic::TypeId> uniqIds;
                for (auto const& row : extensionToDecoders[extension])
                {
                    for (auto const& t : row.types)
                    {
                        if (uniqIds.insert(t.typeId).second)
                        {
                            auto const* td = Mosaic::TypeSystemUtilities::getTypeDescriptor(t.typeId);

                            if (td != nullptr)
                            {
                                String shortName = String(td->name);
                                if (uniq.insert(shortName).second)
                                {
                                    typeNames.append(std::move(shortName));
                                }
                            }
                            else
                            {
                                String fallback;
                                if (auto* td = Mosaic::TypeRegistry::get().findType(t.typeId))
                                {
                                    fallback = td->name;
                                }
                                else
                                {
                                    fallback = String("Type");
                                }
                                if (uniq.insert(fallback).second)
                                {
                                    typeNames.append(std::move(fallback));
                                }
                            }
                        }
                    }
                }
                tooltip.removeAll();
            }

            if (!filter.isEmpty())
            {
                String hay = extension + " " + getPreferredFor(extension);
                for (auto const& n : typeNames)
                {
                    hay += " ";
                    hay += n;
                }
                if (hay.findFirst(filter) == String::InvalidIndex)
                {
                    bool found = false;

                    for (auto const& row : extensionToDecoders[extension])
                    {
                        if (row.decoderId.findFirst(filter) != String::InvalidIndex)
                        {
                            found = true;
                            break;
                        }
                    }

                    if (!found)
                    {
                        continue;
                    }
                }
            }

            ImGui::tableNextRow();
            ImGui::tableSetColumnIndex(0);
            ImGui::text(String(".") + extension);
            if (ImGui::isItemHovered())
            {
                rowHovered = true;
            }

            ImGui::tableSetColumnIndex(1);
            if (typeNames.isEmpty())
            {
                ImGui::text("-");
                if (ImGui::isItemHovered())
                {
                    rowHovered = true;
                }
            }
            else
            {
                // Join up to 3 names, then ellipsis
                String joined;
                size_t limit = std::min<size_t>(typeNames.getCount(), 3);
                for (size_t i = 0; i < limit; ++i)
                {
                    if (i > 0)
                    {
                        joined += ", ";
                    }
                    joined += typeNames[i];
                }
                if (typeNames.getCount() > limit)
                {
                    joined += ", ...";
                }
                ImGui::text(joined);
                if (ImGui::isItemHovered())
                {
                    rowHovered = true;
                }
                if (ImGui::isItemHovered())
                {
                    if (ImGui::beginTooltip())
                    {
                        HashSet<Mosaic::TypeId> shown;
                        for (auto const& row : extensionToDecoders[extension])
                        {
                            for (auto const& t : row.types)
                            {
                                if (!shown.insert(t.typeId).second)
                                {
                                    continue;
                                }
                                auto const* td = Mosaic::TypeSystemUtilities::getTypeDescriptor(t.typeId);
                                if (td != nullptr)
                                {
                                    ImGui::text(String(td->qualifiedName));
                                }
                                else
                                {
                                    String typeName;
                                    if (auto* td = Mosaic::TypeRegistry::get().findType(t.typeId))
                                    {
                                        typeName = td->name;
                                    }
                                    else
                                    {
                                        typeName = String("Type");
                                    }
                                    ImGui::text(typeName);
                                }
                            }
                        }
                        ImGui::endTooltip();
                    }
                }
            }

            ImGui::tableSetColumnIndex(2);
            {
                bool const hasOptions = !extensionToDecoders[extension].isEmpty();
                ImGui::beginDisabled(!hasOptions);
                String current = getPreferredFor(extension);
                float const width = ImGui::getContentSize().x;
                ImGui::setNextItemWidth(width);
                String preview = current.isEmpty() ? String("(none)") : makeDecoderLabel(current);
                if (ImGui::beginCombo(String("##pref_") + extension, preview))
                {
                    if (ImGui::selectable("(none)", current.isEmpty()))
                    {
                        setPreferredFor(extension, "");
                    }

                    for (auto const& row : extensionToDecoders[extension])
                    {
                        bool selected = (row.decoderId == current);
                        String label = makeDecoderLabel(row.decoderId);
                        if (ImGui::selectable(label, selected))
                        {
                            setPreferredFor(extension, row.decoderId);
                        }
                    }
                    ImGui::endCombo();
                }
                ImGui::endDisabled();
                if (ImGui::isItemHovered())
                {
                    rowHovered = true;
                }
            }

            ImGui::tableSetColumnIndex(3);
            {
                auto encIt = extensionToEncoders.find(extension);
                bool const hasOptions = (encIt != extensionToEncoders.end() && !encIt->second.isEmpty());
                ImGui::beginDisabled(!hasOptions);
                String current = getPreferredEncoderFor(extension);
                float const width = ImGui::getContentSize().x;
                ImGui::setNextItemWidth(width);
                String preview = current.isEmpty() ? String("(none)") : makeEncoderLabel(current);
                if (ImGui::beginCombo(String("##enc_") + extension, preview))
                {
                    if (ImGui::selectable("(none)", current.isEmpty()))
                    {
                        setPreferredEncoderFor(extension, "");
                    }

                    if (encIt != extensionToEncoders.end())
                    {
                        HashSet<String> seen;
                        for (auto const& row : encIt->second)
                        {
                            if (!seen.insert(row.encoderId).second)
                            {
                                continue;
                            }
                            bool selected = (row.encoderId == current);
                            String label = makeEncoderLabel(row.encoderId);

                            if (ImGui::selectable(label, selected))
                            {
                                setPreferredEncoderFor(extension, row.encoderId);
                            }
                        }
                    }
                    ImGui::endCombo();
                }
                ImGui::endDisabled();
                if (ImGui::isItemHovered())
                {
                    rowHovered = true;
                }
            }

            ImGui::tableSetColumnIndex(4);
            {
                bool hasOptions = false;
                Vector<UI::DocumentViewInfo> docInfos;
                if (auto* viewService = tryGetService<ViewService>())
                {
                    auto& registry = viewService->getRegistry();
                    docInfos = registry.getDocumentViewsForExtension(extension);
                    hasOptions = !docInfos.isEmpty();
                }
                ImGui::beginDisabled(!hasOptions);
                String current = getDefaultDocumentFor(extension);
                float const width = ImGui::getContentSize().x;
                ImGui::setNextItemWidth(width);
                String preview = current.isEmpty() ? String("(auto)") : makeDocumentLabel(current);
                if (ImGui::beginCombo(String("##doc_") + extension, preview))
                {
                    if (ImGui::selectable("(auto)", current.isEmpty()))
                    {
                        setDefaultDocumentFor(extension, "");
                    }

                    for (auto const& info : docInfos)
                    {
                        bool selected = (info.id == current);
                        String label = makeDocumentLabel(info.id);
                        if (ImGui::selectable(label, selected))
                        {
                            setDefaultDocumentFor(extension, info.id);
                        }
                    }
                    ImGui::endCombo();
                }
                ImGui::endDisabled();
                if (ImGui::isItemHovered())
                {
                    rowHovered = true;
                }
            }

            if (rowHovered)
            {
                ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, ImGui::getColorU32(ImGui::Color::HeaderHovered));
            }
        }

        ImGui::endTable();
    }

    void AssociationsView::renderGroupedByType()
    {
        // Build map typeName -> extension list (short names via TypeRegistry)
        HashMap<String, Vector<String>> byType;
        for (auto const& [extension, rows] : extensionToDecoders)
        {
            for (auto const& row : rows)
            {
                for (auto const& t : row.types)
                {
                    String key;
                    if (auto* td = Mosaic::TypeRegistry::get().findType(t.typeId))
                    {
                        key = td->name;
                    }
                    else
                    {
                        key = String("Type");
                    }
                    byType[key].append(extension);
                }
            }
        }

        Vector<String> typeKeys;

        typeKeys.reserve(byType.getCount());
        for (auto const& [k, _] : byType)
        {
            typeKeys.append(k);
        }
        std::sort(typeKeys.begin(), typeKeys.end());

        for (auto const& typeName : typeKeys)
        {
            if (!ImGui::collapsingHeader(typeName))
            {
                continue;
            }

            auto& list = byType[typeName];
            // Deduplicate extensions in grouped mode
            std::sort(list.begin(), list.end());
            list.removeRange(std::unique(list.begin(), list.end()), list.end());

            if (!ImGui::beginTable(String("Associations_") + typeName, 5, ImGui::TableFlags::RowBg | ImGui::TableFlags::BordersOuter | ImGui::TableFlags::Resizable))
            {
                continue;
            }

            ImGui::tableSetupColumn("Extension", ImGui::TableColumnFlags::WidthFixed, 160.0f);
            ImGui::tableSetupColumn("Decoders", ImGui::TableColumnFlags::WidthStretch, 1.0f);
            ImGui::tableSetupColumn("Encoders", ImGui::TableColumnFlags::WidthStretch, 1.0f);
            ImGui::tableSetupColumn("Documents", ImGui::TableColumnFlags::WidthStretch, 1.0f);
            ImGui::tableSetupColumn("Available Decoders", ImGui::TableColumnFlags::WidthStretch, 1.0f);
            ImGui::tableHeadersRow();

            for (auto const& extension : list)
            {
                if (!filter.isEmpty())
                {
                    String const hay = extension + " " + getPreferredFor(extension);

                    if (hay.findFirst(filter) == String::InvalidIndex)
                    {
                        bool found = false;
                        for (auto const& row : extensionToDecoders[extension])
                        {
                            if (row.decoderId.findFirst(filter) != String::InvalidIndex)
                            {
                                found = true;
                                break;
                            }
                        }

                        if (!found)
                        {
                            continue;
                        }
                    }
                }

                ImGui::tableNextRow();
                ImGui::tableSetColumnIndex(0);
                ImGui::text(String(".") + extension);

                ImGui::tableSetColumnIndex(1);
                {
                    bool const hasOptions = !extensionToDecoders[extension].isEmpty();
                    ImGui::beginDisabled(!hasOptions);
                    String current = getPreferredFor(extension);
                    float const width = ImGui::getContentSize().x;
                    ImGui::setNextItemWidth(width);
                    String preview = current.isEmpty() ? String("(none)") : makeDecoderLabel(current);
                    if (ImGui::beginCombo(String("##pref_") + extension, preview))
                    {
                        if (ImGui::selectable("(none)", current.isEmpty()))
                        {
                            setPreferredFor(extension, "");
                        }

                        for (auto const& row : extensionToDecoders[extension])
                        {
                            bool selected = (row.decoderId == current);
                            String label = makeDecoderLabel(row.decoderId);
                            if (ImGui::selectable(label, selected))
                            {
                                setPreferredFor(extension, row.decoderId);
                            }
                        }
                        ImGui::endCombo();
                    }
                    ImGui::endDisabled();
                }

                ImGui::tableSetColumnIndex(2);
                {
                    auto encIt = extensionToEncoders.find(extension);
                    bool const hasOptions = (encIt != extensionToEncoders.end() && !encIt->second.isEmpty());
                    ImGui::beginDisabled(!hasOptions);
                    String current = getPreferredEncoderFor(extension);
                    float const width = ImGui::getContentSize().x;
                    ImGui::setNextItemWidth(width);
                    String preview = current.isEmpty() ? String("(none)") : makeEncoderLabel(current);
                    if (ImGui::beginCombo(String("##enc_") + extension, preview))
                    {
                        if (ImGui::selectable("(none)", current.isEmpty()))
                        {
                            setPreferredEncoderFor(extension, "");
                        }

                        if (encIt != extensionToEncoders.end())
                        {
                            HashSet<String> seen;
                            for (auto const& row : encIt->second)
                            {
                                if (!seen.insert(row.encoderId).second)
                                {
                                    continue;
                                }
                                bool selected = (row.encoderId == current);
                                String label = makeEncoderLabel(row.encoderId);

                                if (ImGui::selectable(label, selected))
                                {
                                    setPreferredEncoderFor(extension, row.encoderId);
                                }
                            }
                        }
                        ImGui::endCombo();
                    }
                    ImGui::endDisabled();
                }

                ImGui::tableSetColumnIndex(3);
                {
                    bool hasOptions = false;
                    Vector<UI::DocumentViewInfo> docInfos;
                    if (auto* viewService = tryGetService<ViewService>())
                    {
                        auto& registry = viewService->getRegistry();
                        docInfos = registry.getDocumentViewsForExtension(extension);
                        hasOptions = !docInfos.isEmpty();
                    }
                    ImGui::beginDisabled(!hasOptions);
                    String current = getDefaultDocumentFor(extension);
                    float const width = ImGui::getContentSize().x;
                    ImGui::setNextItemWidth(width);
                    String preview = current.isEmpty() ? String("(auto)") : makeDocumentLabel(current);
                    if (ImGui::beginCombo(String("##doc_") + extension, preview))
                    {
                        if (ImGui::selectable("(auto)", current.isEmpty()))
                        {
                            setDefaultDocumentFor(extension, "");
                        }

                        for (auto const& info : docInfos)
                        {
                            bool selected = (info.id == current);
                            String label = makeDocumentLabel(info.id);
                            if (ImGui::selectable(label, selected))
                            {
                                setDefaultDocumentFor(extension, info.id);
                            }
                        }
                        ImGui::endCombo();
                    }
                    ImGui::endDisabled();
                }

                ImGui::tableSetColumnIndex(4);
                {
                    bool first = true;
                    HashSet<String> seen;
                    for (auto const& row : extensionToDecoders[extension])
                    {
                        if (!seen.insert(row.decoderId).second)
                        {
                            continue;
                        }

                        if (!first)
                        {
                            ImGui::sameLine();
                        }
                        first = false;
                        ImGui::text(makeDecoderLabel(row.decoderId));
                    }
                }
            }

            ImGui::endTable();
        }
    }

    String AssociationsView::makeDecoderLabel(String const& decoderId) const
    {
        return decoderId;
    }

    String AssociationsView::makeEncoderLabel(String const& encoderId) const
    {
        return encoderId;
    }

    String AssociationsView::makeDocumentLabel(String const& viewId) const
    {
        return viewId;
    }

    String AssociationsView::getPreferredEncoderFor(String const& extension) const
    {
        if (settings == nullptr)
        {
            return {};
        }

        String const ext = sanitizeExt(extension);

        try
        {
            auto const json = settings->get<nlohmann::json>("data/associations/encoders");
            if (json.is_object() && json.contains(std::string(ext)))
            {
                return json[std::string(ext)].get<std::string>();
            }
        }
        catch (...)
        {
        }

        return {};
    }

    void AssociationsView::setPreferredEncoderFor(String const& extension, StringView encoderId) const
    {
        if (settings == nullptr)
        {
            return;
        }

        String const ext = sanitizeExt(extension);

        try
        {
            auto json = settings->get<nlohmann::json>("data/associations/encoders");
            if (!json.is_object())
            {
                json = nlohmann::json::object();
            }

            if (encoderId.isEmpty())
            {
                json.erase(std::string(ext));
            }
            else
            {
                json[std::string(ext)] = std::string(String(encoderId));
            }

            settings->set("data/associations/encoders", json);
        }
        catch (...)
        {
        }
    }

    String AssociationsView::getDefaultDocumentFor(String const& extension) const
    {
        if (settings == nullptr)
        {
            return {};
        }
        String const key = String("data/associations/documents/") + sanitizeExt(extension);
        settings->registerSetting(key, String());
        return settings->get<String>(key);
    }

    void AssociationsView::setDefaultDocumentFor(String const& extension, StringView viewId) const
    {
        if (settings == nullptr)
        {
            return;
        }
        String const key = String("data/associations/documents/") + sanitizeExt(extension);
        settings->registerSetting(key, String());
        settings->set<String>(key, String(viewId));
    }
}
