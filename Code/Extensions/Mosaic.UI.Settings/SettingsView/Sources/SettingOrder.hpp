#pragma once

#include "Mosaic/Core/HashMap.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"

#include <optional>

namespace Mosaic
{
    /// Clean utility to define custom ordering for settings headers and sections.
    /// Without this, headers are ordered alphabetically, but we want "Visual Theme" before "Ambient Visuals".
    ///
    /// Uses Optional - if an item has no defined order, it appears last (alphabetically).
    /// The ONLY way to control ordering is by defining the order list.
    class SettingOrder final
    {
    public:
        /// Register the desired order for headers within a category
        static void setHeaderOrder(String const& categoryId, Vector<String> const& headerOrder);

        /// Get the order position of a header (0 = first, 1 = second, etc.)
        /// Returns std::nullopt for headers not in the defined order (appear last, alphabetically)
        static Optional<size_t> getHeaderOrder(String const& categoryId, String const& headerName);

        /// Register the desired order for sections within a specific header
        static void setSectionOrder(String const& categoryId, String const& headerName, Vector<String> const& sectionOrder);

        /// Get the order position of a section within a header
        /// Returns std::nullopt for sections not in the defined order (appear last, alphabetically)
        static Optional<size_t> getSectionOrder(String const& categoryId, String const& headerName, String const& sectionName);

    private:
        // Map: categoryId -> (headerName -> order_position)
        static HashMap<String, HashMap<String, size_t>> s_headerOrders;

        // Map: categoryId -> headerName -> (sectionName -> order_position)
        static HashMap<String, HashMap<String, HashMap<String, size_t>>> s_sectionOrders;
    };
}
