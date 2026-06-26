#pragma once

#include "Mosaic/Core/HashMap.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"

#include <functional>
#include <optional>

namespace Mosaic
{
    /// Defines ordering for settings categories using explicit lists rather than numeric priorities.
    /// Supports core categories (General, Keyboard, etc.) and extension dependencies ("after" relationships).
    class CategoryOrder final
    {
    public:
        /// Set the order of core (non-extension) categories
        /// These appear first, in the specified order
        static void setCoreOrder(Vector<String> const& coreOrder);

        /// Get the order position of a core category (0 = first, 1 = second, etc.)
        /// Returns std::nullopt for categories not in the core order
        static Optional<size_t> getCoreOrder(String const& categoryId);

        /// Register that an extension category should appear after another category
        /// Example: setAfterDependency("AI.Chat.appearance", "AI.Chat.backend")
        static void setAfterDependency(String const& categoryId, String const& afterCategoryId);

        /// Get all extension categories that depend on the given category
        static Vector<String> getDependentCategories(String const& categoryId);

        /// Sort all categories according to the defined ordering:
        /// 1. Core categories (in defined order)
        /// 2. Extension categories (respecting "after" dependencies, then alphabetical)
        static Vector<String> sortCategories(Vector<String> const& categoryIds,
                                             std::function<bool(String const&)> isExtensionCategory);

        /// Clear all ordering definitions (useful for testing)
        static void clear();

    private:
        // Core category ordering: categoryId -> order_position
        static HashMap<String, size_t> s_coreOrders;

        // Extension dependencies: categoryId -> afterCategoryId
        static HashMap<String, String> s_afterDependencies;

        // Helper: Topologically sort extension categories respecting dependencies
        static Vector<String> topologicalSort(Vector<String> const& extensionCategories);
    };
}
