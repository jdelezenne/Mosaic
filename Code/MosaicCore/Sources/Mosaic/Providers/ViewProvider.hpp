#pragma once

#include "Mosaic/Extensions/Provider.hpp"

#include "Mosaic/Core/Pointers.hpp"

#include <functional>

namespace Mosaic
{
    enum class ViewType
    {
        Panel,     // Dockable panel (like InfoPanel, NavigationPane)
        Document,  // Document window (like FileSystemView)
        Dialog,    // Modal or non-modal dialog
        Overlay,   // Overlay UI element
        Widget,    // Small UI widget
    };

    enum class DockLocation
    {
        Left,
        Right,
        Top,
        Bottom,
        Center,
        Floating,
    };

    struct ViewInfo
    {
        String name;
        String displayName;
        String description;
        ViewType type = ViewType::Panel;
        DockLocation preferredLocation = DockLocation::Right;
        bool canFloat = true;
        bool canClose = true;
        bool isVisible = true;
        int minWidth = 0;
        int minHeight = 0;
        int preferredWidth = 0;
        int preferredHeight = 0;
    };

    class View
    {
    public:
        virtual ~View() = default;

        // View lifecycle
        virtual bool initialize() = 0;
        virtual void finalize() = 0;
        virtual bool isInitialized() const = 0;

        // View information
        virtual ViewInfo const& getViewInfo() const = 0;
        virtual void setViewInfo(ViewInfo const& info) = 0;

        // Rendering
        virtual void render() = 0;
        virtual void update(float deltaTime) = 0;

        // Visibility
        virtual bool getIsVisible() const = 0;
        virtual void setIsVisible(bool value) = 0;

        // Event handling
        virtual void onShow() = 0;
        virtual void onHide() = 0;
        virtual void onFocus() = 0;
        virtual void onLostFocus() = 0;
        virtual bool onClose() = 0;  // Return false to prevent closing

    protected:
        View() = default;
    };

    class ViewProvider : public Provider
    {
    protected:
        ViewProvider() = default;

    public:
        ~ViewProvider() override = default;

        // View creation
        virtual std::unique_ptr<View> createView(String const& viewName) = 0;
        virtual Vector<String> getAvailableViews() const = 0;
        virtual ViewInfo getViewInfo(String const& viewName) const = 0;

        // View management
        virtual bool canCreateView(String const& viewName) const = 0;
        virtual void destroyView(String const& viewName) = 0;
    };
}
