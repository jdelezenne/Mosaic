#include "CategoryOrder.hpp"

#include "Mosaic/Core/HashSet.hpp"

#include <algorithm>

namespace Mosaic
{
    HashMap<String, size_t> CategoryOrder::s_coreOrders;
    HashMap<String, String> CategoryOrder::s_afterDependencies;

    void CategoryOrder::setCoreOrder(Vector<String> const& coreOrder)
    {
        s_coreOrders.removeAll();

        // Assign order positions: first category gets 0, second gets 1, etc.
        for (size_t i = 0; i < coreOrder.getCount(); ++i)
        {
            s_coreOrders[coreOrder[i]] = i;
        }
    }

    Optional<size_t> CategoryOrder::getCoreOrder(String const& categoryId)
    {
        auto it = s_coreOrders.find(categoryId);
        if (it == s_coreOrders.end())
        {
            return std::nullopt;  // Not a core category
        }

        return it->second;
    }

    void CategoryOrder::setAfterDependency(String const& categoryId, String const& afterCategoryId)
    {
        s_afterDependencies[categoryId] = afterCategoryId;
    }

    Vector<String> CategoryOrder::getDependentCategories(String const& categoryId)
    {
        Vector<String> dependents;

        for (auto const& pair : s_afterDependencies)
        {
            if (pair.second == categoryId)
            {
                dependents.pushBack(pair.first);
            }
        }

        return dependents;
    }

    Vector<String> CategoryOrder::sortCategories(
        Vector<String> const& categoryIds,
        std::function<bool(String const&)> isExtensionCategory)
    {
        Vector<String> coreCategories;
        Vector<String> extensionCategories;

        // Separate core and extension categories
        for (String const& categoryId : categoryIds)
        {
            if (isExtensionCategory(categoryId))
            {
                extensionCategories.pushBack(categoryId);
            }
            else
            {
                coreCategories.pushBack(categoryId);
            }
        }

        // Sort core categories by defined order
        std::sort(coreCategories.begin(), coreCategories.end(), [](String const& a, String const& b)
                  {
                      auto orderA = getCoreOrder(a);
                      auto orderB = getCoreOrder(b);

                      // Both have defined order - sort by order position
                      if (orderA && orderB)
                      {
                          return *orderA < *orderB;
                      }

                      // Only A has defined order - A comes first
                      if (orderA && !orderB)
                      {
                          return true;
                      }

                      // Only B has defined order - B comes first
                      if (!orderA && orderB)
                      {
                          return false;
                      }

                      // Neither has defined order - alphabetical
                      return a < b;
                  });

        // Sort extension categories with dependency resolution
        Vector<String> sortedExtensions = topologicalSort(extensionCategories);

        // Combine results: core categories first, then extension categories
        Vector<String> result;
        result.reserve(categoryIds.getCount());

        result.insert(result.end(), coreCategories.begin(), coreCategories.end());
        result.insert(result.end(), sortedExtensions.begin(), sortedExtensions.end());

        return result;
    }

    void CategoryOrder::clear()
    {
        s_coreOrders.removeAll();
        s_afterDependencies.removeAll();
    }

    Vector<String> CategoryOrder::topologicalSort(Vector<String> const& extensionCategories)
    {
        // Build adjacency list for dependencies
        HashMap<String, Vector<String>> graph;
        HashMap<String, int> inDegree;

        // Initialize all categories with 0 in-degree
        for (String const& category : extensionCategories)
        {
            inDegree[category] = 0;
            graph[category] = Vector<String>();
        }

        // Build dependency graph
        for (String const& category : extensionCategories)
        {
            auto dependencyIt = s_afterDependencies.find(category);
            if (dependencyIt != s_afterDependencies.end())
            {
                String const& dependency = dependencyIt->second;

                // Only add edge if both categories are in our list
                if (inDegree.find(dependency) != inDegree.end())
                {
                    graph[dependency].pushBack(category);
                    inDegree[category]++;
                }
            }
        }

        // Kahn's algorithm for topological sorting
        Vector<String> queue;
        Vector<String> result;

        // Start with categories that have no dependencies
        for (auto const& pair : inDegree)
        {
            if (pair.second == 0)
            {
                queue.pushBack(pair.first);
            }
        }

        // Sort initial queue alphabetically for consistent results
        std::sort(queue.begin(), queue.end());

        while (!queue.isEmpty())
        {
            String current = queue.front();
            queue.removeAt(queue.cbegin());
            result.pushBack(current);

            // Process all categories that depend on current
            Vector<String> newlyAvailable;

            for (String const& dependent : graph[current])
            {
                inDegree[dependent]--;
                if (inDegree[dependent] == 0)
                {
                    newlyAvailable.pushBack(dependent);
                }
            }

            // Sort newly available categories alphabetically and add to queue
            std::sort(newlyAvailable.begin(), newlyAvailable.end());
            queue.insert(queue.end(), newlyAvailable.begin(), newlyAvailable.end());
        }

        // If we couldn't sort all categories, there might be cycles
        // Fall back to alphabetical sorting for any remaining categories
        if (result.getCount() != extensionCategories.getCount())
        {
            Vector<String> remaining;
            HashSet<String> processed(result.begin(), result.end());

            for (String const& category : extensionCategories)
            {
                if (processed.find(category) == processed.end())
                {
                    remaining.pushBack(category);
                }
            }

            std::sort(remaining.begin(), remaining.end());
            result.insert(result.end(), remaining.begin(), remaining.end());
        }

        return result;
    }
}
