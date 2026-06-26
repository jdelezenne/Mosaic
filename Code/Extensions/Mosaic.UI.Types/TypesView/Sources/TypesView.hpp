#pragma once

#include "Mosaic/Core/CallbackManager.hpp"
#include "Mosaic/Core/TypeInfo/AttributeDescriptor.hpp"
#include "Mosaic/Core/TypeInfo/TypeRegistry.hpp"
#include "Mosaic/Extensions/ExtensionService.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/NotificationService.hpp"
#include "Mosaic/UI/DropdownButton.hpp"
#include "Mosaic/UI/DropdownSearchBox.hpp"
#include "Mosaic/UI/FilterDropdownButton.hpp"
#include "Mosaic/UI/IWindowService.hpp"
#include "Mosaic/UI/SearchBox.hpp"
#include "Mosaic/UI/ToolView.hpp"

namespace Mosaic
{

    /// @brief Type registry viewer showing registered types in hierarchical or flat list
    class TypesView final : public UI::ToolView
    {
    private:
        SystemService& systemService;
        TypeRegistry& typeRegistry;
        ExtensionService& extensionService;
        UI::IWindowService& windowService;
        NotificationService& notificationService;

        // UI state from settings
        enum class ViewMode
        {
            Hierarchical, // Show types in hierarchical tree by category/namespace
            Flat,         // Show types in flat list
        };
        ViewMode viewMode = ViewMode::Hierarchical;

        bool showNamespace = false;        // Show full namespace paths
        bool showTypeInfo = true;          // Show additional type info (size, abstract, etc.)
        bool showMembers = true;           // Show type members in child nodes
        bool showInheritedMembers = false; // Show inherited members in tree and tables
        bool groupByModule = true;         // Group types by module

        // UI components
        UI::SearchBox searchBox;
        String searchText;
        UI::DropdownSearchBox moduleDropdownSearchBox;
        String moduleFilter;
        FilterDropdownButton traitsFilterDropdownButton;
        FilterDropdownButton kindFilterDropdownButton;
        UI::DropdownButton viewDropdownButton;
        UI::DropdownButton optionsDropdownButton;

        // Traits filtering state
        mutable Vector<String> allTraits;           // All discovered traits
        mutable HashMap<String, bool> traitFilters; // Trait name -> enabled state
        mutable bool traitCacheDirty = true;

        // Kind filtering state
        mutable Vector<String> allKinds;           // All discovered kinds
        mutable HashMap<String, bool> kindFilters; // Kind name -> enabled state
        mutable bool kindCacheDirty = true;

        // Split view state
        int selectedTypeIndex = -1;
        float leftPaneWidth = -1.0f;
        float const splitterThickness = 4.0f;

        // Column sorting state
        enum class SortColumn
        {
            Name,
            Module,
            TypeId,
            Kind,
            Info,
            Size,
        };
        SortColumn sortColumn = SortColumn::Name;
        bool sortAscending = true;

        // Tree expansion state
        mutable HashSet<String> expandedNodes;
        mutable bool shouldScrollToSelected = false;

        // Cached data for performance
        struct TypeDisplayInfo
        {
            TypeId typeId;
            String typeName;
            String fullName;

            String moduleName;
            String modulePath;

            TypeDescriptor const* descriptor;
            bool isEnum = false;
            bool isAbstract = false;
            bool isPolymorphic = false;
            bool isDefaultConstructible = false;
            size_t typeSize = 0;
            String kind;

            Vector<TypeId> derivedTypes;
            Vector<TypeId> baseTypes;
            Vector<FieldDescriptor> fields;
            Vector<PropertyDescriptor> properties;
        };

        mutable Vector<TypeDisplayInfo> cachedTypes;
        mutable HashMap<String, Vector<size_t>> typesByModule;
        mutable bool cacheNeedsUpdate = true;

        // Context menu state
        TypeDisplayInfo const* contextMenuType = nullptr;

        // Async UI state
        std::shared_ptr<Thenable<String>> activeInputBox;

        // Extension event callbacks
        CallbackHandle extensionLoadedHandle;
        CallbackHandle extensionUnloadingHandle;

    public:
        TypesView();
        ~TypesView() override;

        bool initialize() override;
        void finalize() override;

    protected:
        void renderToolBar() override;
        void renderStatusBar() override;
        void renderContent() override;
        bool refresh() override;

    private:
        void loadSettings();
        void saveSettings();

        // Type rendering methods
        void renderHierarchicalView();
        void renderFlatView();
        void renderTypeDetailsPanel(TypeDisplayInfo const& typeInfo);

        void renderTypeTree(String const& moduleName, Vector<size_t> const& typeIndices, int depth = 0);
        void renderTypeTreeWithColumns(String const& moduleName, Vector<size_t> const& typeIndices);
        void renderTypeNode(TypeDisplayInfo const& typeInfo, int depth = 0);
        void renderTypeNodeWithColumns(TypeDisplayInfo const& typeInfo, int depth = 0);
        void renderTypeRelationshipGroup(String const& title, Vector<TypeId> const& typeIds, String const& icon, int depth);
        void renderEnumValuesGroup(TypeDisplayInfo const& typeInfo, int depth);
        void renderFieldsGroup(TypeDisplayInfo const& typeInfo, int depth);
        void renderPropertiesGroup(TypeDisplayInfo const& typeInfo, int depth);

        // Tree with columns renderers
        void renderTypeRelationshipGroupWithColumns(String const& title, Vector<TypeId> const& typeIds, String const& icon, int depth);
        void renderEnumValuesGroupWithColumns(TypeDisplayInfo const& typeInfo, int depth);
        void renderFieldsGroupWithColumns(TypeDisplayInfo const& typeInfo, int depth);
        void renderPropertiesGroupWithColumns(TypeDisplayInfo const& typeInfo, int depth);

        // Dropdown renderers
        void renderViewDropdown();
        void renderTraitsDropdown();
        void renderKindDropdown();
        void renderOptionsDropdown();

        // Details panel rendering
        void renderDetailsTable(TypeDisplayInfo const& typeInfo);
        void renderEnumValuesTable(TypeDisplayInfo const& typeInfo);
        void renderInheritanceTable(TypeDisplayInfo const& typeInfo);
        void renderFieldsTable(TypeDisplayInfo const& typeInfo);
        void renderPropertiesTable(TypeDisplayInfo const& typeInfo);
        bool renderMemberFilter(char const* id, String& filterText, char const* placeholder);

        // Helper methods
        void updateTypeCache() const;
        String getTypeIcon(TypeDisplayInfo const& typeInfo) const;
        String getTypeTooltip(TypeDisplayInfo const& typeInfo) const;
        bool matchesSearchFilter(TypeDisplayInfo const& typeInfo) const;
        String formatTypeSize(size_t size) const;
        String formatTypeId(TypeId typeId) const;
        String getMemberTypeCodicon(TypeId typeId) const;
        String getDisplayNameOrFallback(AttributeCollection const& attributes, String const& fallback) const;
        String getAccessString(bool canRead, bool canWrite) const;
        void renderTypeLinkCell(TypeId typeId, size_t uniqueIndex) const;
        void renderTypeNameCell(TypeId typeId, String const& fallbackName, size_t uniqueIndex) const;
        String formatAttributesTooltip(AttributeCollection const& attributes, TypeId valueTypeId, String const& memberTypeName, bool synthesizeDefault = true) const;

        // View-model for members to reduce duplication
        enum class MemberKind
        {
            Field,
            Property
        };
        struct MemberRow
        {
            MemberKind kind;
            String displayName;
            TypeId memberTypeId;
            String memberTypeName;
            String memberTypePrettyName; // Fallback when registry lookup fails
            TypeId ownerTypeId;
            String ownerName;
            size_t offset = 0; // fields only
            size_t size = 0;   // fields only
            bool canRead = false;
            bool canWrite = false;
            String icon;
            AttributeCollection attributes;
        };

        Vector<MemberRow> buildFieldRows(TypeDisplayInfo const& typeInfo, String const& filter) const;
        Vector<MemberRow> buildPropertyRows(TypeDisplayInfo const& typeInfo, String const& filter) const;

        // Context menu and search
        void renderContextMenu();
        void showFindByIdDialog();
        bool findAndSelectTypeById(String const& idStr);
        void copyToClipboard(String const& text);
        bool isValidTypeId(String const& str) const;

        // Selection helpers
        void selectType(int index);
        bool isTypeSelected(int index) const;

        // Module helpers
        Vector<String> getUniqueModules() const;
        Vector<String> getFilteredModules(String const& searchText) const;
        String getModuleIcon(String const& module) const;

        // Trait helpers
        void updateTraitCache() const;

        // Kind helpers
        void updateKindCache() const;

        // Field/Property helpers
        Vector<FieldDescriptor> getFieldsForType(TypeId typeId) const;
        Vector<PropertyDescriptor> getPropertiesForType(TypeId typeId) const;

        // Tree expansion helpers
        void expandAllNodes();
        void collapseAllNodes();

        // Sorting helpers
        void sortCachedTypes();
        void handleColumnHeaderClick(SortColumn column);

        // Selection and navigation helpers
        void navigateToType(TypeId typeId);
        void selectAndScrollToType(TypeId typeId);

        // Type hierarchy helpers
        Vector<TypeId> getBaseTypesForType(TypeId targetTypeId) const;

        // Settings helpers
        void refreshFromSettings();
    };
}
