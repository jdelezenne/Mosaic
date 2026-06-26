# Mosaic Project Guidelines

This document contains Mosaic-specific patterns, conventions, and architectural guidelines. For general C++ coding standards, see [CODING_GUIDELINES.md](CODING_GUIDELINES.md).

## Core Type and API Conventions

- Prefer Mosaic core types in project code and APIs: `String`, `StringView`, `Vector<T>`, `Optional<T>`, and `Result<T, E>`.
- Convert to/from standard library types only at boundaries (system APIs, third-party libraries).
- Prefer container helpers like `.contains()` over iterator comparisons such as `find(...) != end()`.

Examples:

```cpp
// Preferred
Vector<String> names;
if (names.contains("Alice"))
{
    // ...
}

Optional<User> maybeUser = userRepository->findById(id);
Result<User, LoadError> loaded = userRepository->load(id);

// Avoid (in project-facing code)
std::vector<std::string> names;
if (names.find("Alice") != names.end()) { }
std::optional<User> maybeUser;
std::expected<User, LoadError> loaded;
```

## Value and Error Semantics

- Use `Optional<T>` for legitimate absence; do not use sentinel values like `-1`, empty strings, or special enums to represent "no value".
- Use `Result<T, E>` for operations that can fail with an error. Avoid `bool` with out-parameters, tuples/pairs, or `std::expected`.
- Choose a specific, documented error type `E`.

```cpp
// Optional for absence
Optional<Project> findProjectByName(StringView name);

// Result for fallible operations
enum class SaveError { PermissionDenied, DiskFull, InvalidState };
Result<void, SaveError> saveProject(Project const& project);
```

## Logging Standards

### Use MOSAIC_LOG Macros Consistently

Always use the logging macros with appropriate categories and descriptive messages:

```cpp
// Preferred
MOSAIC_LOG_DEBUG("Application", "Starting initialization process");
MOSAIC_LOG_ERROR("FileSystem", "Failed to open file: {}", filePath);
MOSAIC_LOG_INFO("Extension", "Loaded {} extensions", count);

// Avoid raw std::cout/cerr except for critical startup failures
std::cout << "Debug message" << std::endl;  // Avoid
```

## Assert System Standards

### Use MOSAIC Assert Macros for Runtime Validation

The Mosaic project provides a comprehensive assertion system that integrates with the logging infrastructure. Use the appropriate assertion level based on your validation needs:

```cpp
#include "Mosaic/Core/Assert.hpp"

// Debug-only assertions (compile out in release builds)
MOSAIC_ASSERT(condition, "Component", "Optional message with {} formatting", value);

// Always-enabled assertions (remain in release builds)
MOSAIC_VERIFY(ptr != nullptr, "FileSystem", "File pointer must be valid");

// Critical assertions that terminate on failure
MOSAIC_REQUIRE(initialized, "Application", "System must be initialized before use");
```

### Assert Levels and Usage Guidelines

#### MOSAIC_ASSERT - Debug-Only Validation
Use for development-time checks that help catch bugs during development:

```cpp
// Parameter validation in debug builds
MOSAIC_ASSERT(index >= 0 && index < items.size(), "Container", 
    "Index {} out of bounds for size {}", index, items.size());

// State validation during development
MOSAIC_ASSERT(isInitialized, "Component", "Component must be initialized");

// Precondition checks
MOSAIC_ASSERT(!filePath.empty(), "FileSystem", "File path cannot be empty");
```

#### MOSAIC_VERIFY - Production Validation
Use for checks that should remain active in release builds but allow program continuation:

```cpp
// Service availability checks
MOSAIC_VERIFY(MOSAIC_HAS_SERVICE(FileService), "Application", 
    "FileService must be available");

// Resource validation
MOSAIC_VERIFY(texture != nullptr, "Renderer", "Failed to load texture: {}", path);

// Configuration validation
MOSAIC_VERIFY(settings.windowWidth > 0, "Application", "Invalid window width: {}", 
    settings.windowWidth);
```

#### MOSAIC_REQUIRE - Critical Validation
Use for conditions where failure indicates an unrecoverable error:

```cpp
// System initialization
MOSAIC_REQUIRE(OpenGL::initialize(), "Renderer", "Failed to initialize OpenGL");

// Memory allocation
MOSAIC_REQUIRE(buffer != nullptr, "Memory", "Critical memory allocation failed");

// File system operations
MOSAIC_REQUIRE(std::filesystem::exists(configPath), "Configuration", 
    "Required config file missing: {}", configPath);
```

### Convenience Assert Macros

Use the provided convenience macros for common validation patterns:

```cpp
// Null pointer checks
MOSAIC_ASSERT_NOT_NULL(service, "Component");
MOSAIC_VERIFY_SERVICE(fileService, "Application");

// Range validation  
MOSAIC_ASSERT_RANGE(value, 0, 100, "Configuration");
MOSAIC_ASSERT_VALID_INDEX(index, container, "Container");

// Container validation
MOSAIC_ASSERT_NOT_EMPTY(fileList, "FileSystem");

// Initialization checks
MOSAIC_REQUIRE_INIT(glContext != nullptr, "Renderer", "OpenGL context");
```

### Assert Categories

Use consistent, descriptive categories that match your logging categories:

- **"Application"** - Application-level assertions
- **"Component"** - Generic component validation  
- **"FileSystem"** - File and directory operations
- **"Renderer"** - Graphics and rendering operations
- **"Extension"** - Extension loading and management
- **Specific class names** - Use actual class names for targeted validation

### Assert Configuration

Configure assertion behavior during application startup using enum flags for precise control:

```cpp
// Configure assert behavior (typically in Application initialization)
#include "Mosaic/Core/Assert.hpp"

void configureAssertions()
{
    using namespace Mosaic::Assert;
    
    // Set actions for all assertion levels using enum flags
    setActions(AssertAction::Log | AssertAction::Break | AssertAction::Callback);
    
    // Or configure per assertion level
    setActionsForLevel(AssertLevel::Debug, AssertAction::Log | AssertAction::Break);
    setActionsForLevel(AssertLevel::Verify, AssertAction::Log | AssertAction::Callback);  
    setActionsForLevel(AssertLevel::Require, AssertAction::Log | AssertAction::Break | AssertAction::Abort);
    
    // Use custom combinations
    setActions(AssertAction::Log | AssertAction::Break | AssertAction::Callback);  // Development mode
    setActions(AssertAction::Log | AssertAction::Callback);                        // Production mode
    
    // Set custom callback for assertion handling
    setFailureCallback([](AssertFailureInfo const& info) {
        // Custom handling logic - save to crash log, show dialog, etc.
        handleCriticalAssertFailure(info);
    });
    
    // Convenience functions still available for simple cases
    setLogAssertFailures(true);
    setBreakOnAssertFailure(false);  // Disable breaks in production
}
```

### Available Assert Actions

The `AssertAction` enum provides granular control over assertion behavior:

```cpp
enum class AssertAction : uint32_t
{
    None = 0,                    // No action (silent failure)
    Log = 1 << 0,               // Log the failure to logging system
    Break = 1 << 1,             // Trigger debugger break
    Abort = 1 << 2,             // Abort program (for REQUIRE level)
    Callback = 1 << 3,          // Invoke custom callback
};
```

Actions can be combined using bitwise operators:
```cpp
// Custom combinations for different scenarios
auto developmentMode = AssertAction::Log | AssertAction::Break | AssertAction::Callback;
auto productionMode = AssertAction::Log | AssertAction::Callback;
auto debugMode = AssertAction::Log | AssertAction::Break;
auto silentMode = AssertAction::Callback;  // Only custom callback
auto loggingOnly = AssertAction::Log;
```

### Assert Best Practices

#### Message Formatting
Always provide descriptive messages with context:

```cpp
// Preferred - descriptive with context
MOSAIC_ASSERT(x > 0, "Math", "Value must be positive, got {}", x);
MOSAIC_VERIFY(file.isOpen(), "FileSystem", "Unable to open file: {}", filePath);

// Avoid - unclear messages
MOSAIC_ASSERT(x > 0, "Math", "Bad value");
MOSAIC_VERIFY(file.isOpen(), "FileSystem", "File error");
```

#### Error Recovery Patterns
Combine assertions with error recovery:

```cpp
bool loadConfiguration(std::string const& path)
{
    MOSAIC_VERIFY(std::filesystem::exists(path), "Configuration", 
        "Config file not found: {}", path);
    
    if (!std::filesystem::exists(path))
    {
        MOSAIC_LOG_WARNING("Configuration", "Loading default configuration");
        loadDefaultConfiguration();
        return false;
    }
    
    return true;
}
```

#### Performance Considerations
Use appropriate assertion levels to balance safety and performance:

```cpp
// Hot paths - use debug-only assertions
void processPixel(int x, int y)
{
    MOSAIC_ASSERT(x >= 0 && x < width, "Renderer", "X coordinate out of bounds");
    MOSAIC_ASSERT(y >= 0 && y < height, "Renderer", "Y coordinate out of bounds");
    // Processing continues...
}

// Critical operations - use VERIFY or REQUIRE
bool allocateBuffer(size_t size)
{
    MOSAIC_REQUIRE(size > 0, "Memory", "Buffer size must be positive");
    void* buffer = malloc(size);
    MOSAIC_REQUIRE(buffer != nullptr, "Memory", "Failed to allocate {} bytes", size);
    return true;
}
```

### Log Categories

Use consistent, descriptive categories that reflect the subsystem:

- **"Application"** - Main application lifecycle
- **"Window"** - Window system operations  
- **"Extension"** - Extension loading/management
- **"FileSystem"** - File operations
- **"Component"** - Generic component operations
- **Specific component names** - Use actual class/component names for targeted logging

### Error Handling with Logging

Follow the consistent pattern used throughout Mosaic:

```cpp
// Mosaic standard pattern
bool initializeComponent()
{
    MOSAIC_LOG_DEBUG("Component", "Initializing component...");
    
    if (!initializeSubsystem())
    {
        MOSAIC_LOG_ERROR("Component", "Subsystem initialization failed");
        return false;
    }
    
    if (!configureSettings())
    {
        MOSAIC_LOG_ERROR("Component", "Settings configuration failed");
        return false;
    }
    
    MOSAIC_LOG_DEBUG("Component", "Component initialized successfully");
    return true;
}
```

## Include Path Standards

### Always Use Module Root Relative Paths

All C++ include statements for Mosaic project files must use paths relative to the module root, never local relative paths:

```cpp
// ✅ Correct - relative to module root
#include "Mosaic/Core/LogService.hpp"
#include "Mosaic/Data/Scene.hpp" 
#include "Mosaic/Providers/FreeTypeFontProvider.hpp"
#include "Mosaic/UI/Views/FileView.hpp"

// ❌ Incorrect - local relative paths
#include "LogService.hpp"
#include "Scene.hpp"
#include "FreeTypeFontProvider.hpp"
#include "../Views/FileView.hpp"
```

### Rationale

- **Unambiguous paths**: Clear exactly which header is being included
- **Consistent across modules**: Same include syntax whether in same directory or different module
- **Refactoring safe**: Moving files doesn't break includes in other files
- **IDE friendly**: Better IntelliSense and navigation support
- **Build system compatibility**: Works consistently with CMake include paths

### Examples by Module

```cpp
// MosaicCore files
#include "Mosaic/Core/ServiceContainer.hpp"
#include "Mosaic/Storage/FileUtilities.hpp"
#include "Mosaic/Providers/ImageProvider.hpp"

// MosaicUI files  
#include "Mosaic/UI/HexWidget.hpp"
#include "Mosaic/UI/ThemeManager.hpp"

// MosaicApp files
#include "Mosaic/Application.hpp"
#include "Mosaic/UI/Views/SettingsView.hpp"
```

This standard ensures consistent, maintainable include paths throughout the entire Mosaic project.

### Include Order Convention

**Always include your own header file first**, followed by a blank line, then other includes alphabetized by clang-format:

```cpp
// ✅ Correct include order
#include "ComponentService.hpp"

#include "Mosaic/Core/Logging.hpp"

#include <memory>
#include <string>
```

**Standard include order:**
1. **Own header file** (e.g., `"ComponentService.hpp"` in `ComponentService.cpp`)
2. **Blank line**
3. **Project/internal headers** (alphabetized by clang-format)
4. **Blank line** 
5. **System/external library headers** (alphabetized by clang-format)

**Rationale:**
- **Self-contained headers**: Ensures your `.hpp` file has all necessary includes and doesn't rely on implicit dependencies
- **Early error detection**: Missing includes in your header are caught immediately when compiling the `.cpp` file
- **Prevents hidden dependencies**: Avoids accidentally masking missing includes in your header file
- **Industry standard**: Follows established C++ conventions used by major projects and style guides

## Service Management

### Service Registration Pattern

Use the established service locator pattern for core services:

```cpp
// In Application initialization
ServiceContainer& services = serviceContainer;

services.registerService<SystemService>();
services.registerService<SettingsService>();
services.registerService<ExtensionService>();

// Make this container the global instance for macros (lifetime-scoped)
ServiceContext context(services);
```

### Service Access Pattern

Access services through the ServiceLocator:

```cpp
// Using global container macros
auto fontService = MOSAIC_SERVICE(FontService);
return (fontService != nullptr) ? fontService->getBoldFont() : nullptr;

// Or directly from a container instance
auto viewService = serviceContainer.getService<ViewService>();
if (viewService != nullptr)
{
    viewService->openView(id);
}
```

### Built-in Services Are Non-Null (Core/UI/Workspace)

Services provided by the Core, UI, and Workspace modules are guaranteed to be registered during application initialization. Do not compare these built-in service pointers to `nullptr` before using them.

```cpp
// Avoid - redundant null check for built-in services
auto viewService = MOSAIC_SERVICE(ViewService);
if (viewService != nullptr)
{
    viewService->openView(id);
}

// Preferred - built-in services are always available
MOSAIC_SERVICE(ViewService)->openView(id);

// Optional/extension services may be absent - keep checks for those
return extensionService ? extensionService->findProvider(typeId) : nullptr;
```

**Rationale**: Reduces noise and reflects initialization guarantees for built-in services. Keep null checks for optional or extension-provided services only.

### Service Ownership

- **Application owns services** via `std::unique_ptr`
- **ServiceContainer exposes raw pointers** for global access
- **Services are destroyed in Application destructor`

## Extension Architecture

### Extension Loading Pattern

Extensions follow a consistent loading pattern:

```cpp
// Extension discovery and loading
std::vector<std::string> const enabled = settingsService->get<std::vector<std::string>>("extensions/enabled", {});

for (auto const& name : enabled)
{
    if (!extensionService->loadExtension(name))
    {
        MOSAIC_LOG_ERROR("Extension", "Failed to load extension: {}", name);
    }
}
```

### Extension Settings Categories

Extensions register settings in structured categories:

```cpp
struct SettingsCategory
{
    std::string id;          // unique identifier
    std::string name;        // display name  
    std::string description; // optional description
    std::string iconPath;    // optional icon
    int priority = 0;        // sorting priority
    std::vector<SettingDefinition> settings;
};
```

## UI Patterns

### Prefer Mosaic ImGui Wrapper Functions

Always use the Mosaic ImGui wrapper functions with `lowerPascalCase` naming over the original ImGui functions:

```cpp
// ✅ Preferred - Use Mosaic ImGui wrapper functions (lowerPascalCase)
#include "Mosaic/UI/ImGui.hpp"

ImGui::text("Hello, World!");
ImGui::textColored(ImVec4(1, 0, 0, 1), "Red text");
ImGui::textFormat("Counter: {}", count);
ImGui::button("Click Me");
ImGui::inputText("##Filter", filterText);
ImGui::treeNode("Node Label");
ImGui::menuItem("File", "Ctrl+O");

// Modern features with codicon support
ImGui::text("$(folder) Open Folder");
ImGui::button("$(save) Save File");
```

```cpp
// ❌ Avoid - Direct original ImGui functions (PascalCase)
ImGui::Text("Hello, World!");
ImGui::TextColored(ImVec4(1, 0, 0, 1), "Red text");
ImGui::TextUnformatted(text.c_str());
ImGui::Button("Click Me");
ImGui::InputText("##Filter", buffer, sizeof(buffer));
ImGui::TreeNode("Node Label");
ImGui::MenuItem("File", "Ctrl+O");
```

### Available Wrapper Functions

The Mosaic ImGui wrapper provides modern C++ alternatives:

**Text Display:**
- `text()`, `textColored()`, `textDisabled()`, `textWrapped()`
- `textFormat()`, `textColoredFormat()`, `bulletText()`, `bulletTextFormat()`

**Input Widgets:**
- `inputText()`, `inputTextWithHint()`, `inputTextMultiline()`
- `button()`, `smallButton()`, `invisibleButton()`

**Controls:**
- `Checkbox()`, `InputInt()`, `SliderInt()`, `InputFloat()`, `SliderFloat()`
- `ColorEdit4()`, `Selectable()`, `Combo()`

**Layout & Windows:**
- `Begin()`, `BeginPopup()`, `BeginPopupModal()`, `OpenPopup()`
- `treeNode()`, `treeNodeEx()`, `CollapsingHeader()`

**Menus:**
- `BeginMenu()`, `menuItem()`, `BeginTabItem()`

**Utilities:**
- `SetTooltip()`, `SetItemTooltip()`, `SetTooltipFormat()`
- `MeasureText()`, `GetID()`, `PushID()`

### Benefits of Wrapper Functions

- **Codicon support**: Automatic conversion of `$(icon-name)` syntax
- **Modern C++**: Uses `std::string_view`, `std::span`, templates
- **Consistent formatting**: `std::format` integration with `textFormat()` functions
- **Safety**: Better type safety and memory management
- **Performance**: Optimized codicon conversion with caching

### View Creation and Management

Views follow the established lifecycle:

```cpp
// View creation
std::string createView(std::string const& viewTypeID);
std::string createDocumentView(std::string const& path);

// View callbacks
viewService->setViewCreatedCallback([this](std::string const& viewID) {
    onViewCreated(viewID);
});

viewService->setViewCloseCallback([this](std::string const& viewID) -> bool {
    return onViewClosed(viewID);
});
```

### Docking and Layout

Use consistent docking patterns:

```cpp
// Setup docking space
ImGuiID dockSpaceID = ImGui::DockSpace(ImGui::GetID("MainDockSpace"));

// Initialize docking layout once
if (!dockingInitialized)
{
    setupDefaultLayout(dockSpaceID);
    dockingInitialized = true;
}
```

### Font Management (RAII Pattern)

Use Mosaic's scoped font utilities:

```cpp
// Preferred - RAII font management
void renderWithBoldText()
{
    FontUtilities::ScopedFont boldFont(FontUtilities::getBoldFont());
    ImGui::Text("Bold text here");
    // Font automatically restored when scope ends
}

// Or use convenience functions
FontUtilities::textBold("Bold text");
FontUtilities::textScaled("Scaled text", 1.5f);
```

### ImGui std::string Overloads

Prefer ImGui helpers that accept `std::string` (from `imgui_stdlib.h`) instead of raw `char*` buffers, when available.

- **Why**: safer (no fixed-size buffers), fewer copies, simpler code, automatic resize handled by the stdlib helper.
- **How**: include `Mosaic/UI/Common.hpp` in UI files (it includes `<misc/cpp/imgui_stdlib.h>`), then pass `std::string*` to ImGui.

```cpp
// Preferred — std::string overloads (requires imgui_stdlib)
std::string filter;
if (ImGui::InputText("##Filter", &filter, ImGuiInputTextFlags_AutoSelectAll))
{
    // use filter
}

std::string description;
ImGui::InputTextMultiline("##Description", &description, ImVec2(-1, 120));

std::string query;
ImGuiInputTextFlags flags = ImGuiInputTextFlags_EnterReturnsTrue;
if (ImGui::InputTextWithHint("##Search", "Type to search…", &query, flags))
{
    // committed
}
```

```cpp
// Avoid when not required — fixed-size buffers
char filterBuffer[256] = {};
if (ImGui::InputText("##Filter", filterBuffer, sizeof(filterBuffer), ImGuiInputTextFlags_AutoSelectAll))
{
    // risk of truncation / buffer management
}
```

Notes:
- Do not pass `ImGuiInputTextFlags_CallbackResize` when using the `std::string` overloads; resizing is handled automatically.
- Use raw `char*` variants only when you must edit external/owned buffers or integrate with APIs that require them.

### Resource Cleanup Patterns

Follow established cleanup patterns for OpenGL resources:

```cpp
void destroyResources()
{
    if (textureId != 0)
    {
        GLuint id = textureId;
        glDeleteTextures(1, &id);
        textureId = 0;
    }
    
    if (bufferId != 0)
    {
        GLuint id = bufferId;
        glDeleteBuffers(1, &id); 
        bufferId = 0;
    }
}
```

## File System and Data Access

### File Enumeration Pattern

Use the FileEnumerator interface consistently:

```cpp
// Standard enumeration with error handling
std::vector<FileInfo> files;
try
{
    files = enumerator->enumerateDirectory(path);
}
catch (std::exception const& e)
{
    MOSAIC_LOG_ERROR("FileSystem", "Failed to enumerate directory {}: {}", path, e.what());
    return {};
}
```

### Provider Pattern

Data providers follow consistent interfaces:

```cpp
// Provider registration
void registerProvider(std::unique_ptr<BaseProvider> provider)
{
    providers[provider->getTypeID()] = std::move(provider);
}

// Provider lookup
BaseProvider* findProvider(std::string const& typeID) const
{
    auto it = providers.find(typeID);
    return (it != providers.end()) ? it->second.get() : nullptr;
}
```

## Settings Management

### Settings Access Pattern

Use type-safe settings access:

```cpp
// Preferred - with defaults
bool showHidden = settingsService->get<bool>("ui/showHiddenFiles", false);
std::string theme = settingsService->get<std::string>("ui/theme", "Dark");
std::vector<std::string> recent = settingsService->get<std::vector<std::string>>("ui/recentFiles", {});

// Settings modification
settingsService->set<bool>("ui/showHiddenFiles", true);
settingsService->set<std::string>("ui/theme", "Light");
```

### Settings Categories and Organization

Group related settings logically:

- **"ui/"** - User interface preferences
- **"extensions/"** - Extension configuration
- **"application/"** - Application-level settings
- **"[component]/"** - Component-specific settings

## Performance and Memory Management

### Image Caching Pattern

Use the established image cache for UI resources:

```cpp
// Preferred - managed caching
CachedImage const* image = imageCache->getImage("path/to/image.png");
if (image && image->isLoaded)
{
    ImGui::Image(reinterpret_cast<ImTextureID>(image->textureId), 
                 ImVec2(image->width, image->height));
}
```

### Memory Management Guidelines

- **Services**: Owned by Application via `std::unique_ptr`
- **Views**: Managed by ViewService with proper lifecycle callbacks
- **Resources**: Use RAII wrappers (ScopedFont, CachedImage, etc.)
- **Temporary data**: Prefer stack allocation and RAII patterns

## Error Recovery and Robustness

### Graceful Degradation Pattern

Handle missing resources gracefully:

```cpp
// Font fallback example
ImFont* font = FontUtilities::getBoldFont();
if (!font)
{
    font = ImGui::GetDefaultFont(); // Fallback to default
}

// Extension loading with fallback
if (!extensionService->loadExtension(name))
{
    MOSAIC_LOG_WARNING("Extension", "Extension {} unavailable, continuing without it", name);
    // Application continues to function
}
```

### Validation Patterns

Validate inputs and state consistently:

```cpp
bool processFile(std::string const& filePath)
{
    if (filePath.empty())
    {
        MOSAIC_LOG_WARNING("FileSystem", "Empty file path provided");
        return false;
    }
    
    if (!std::filesystem::exists(filePath))
    {
        MOSAIC_LOG_ERROR("FileSystem", "File does not exist: {}", filePath);
        return false;
    }
    
    // Process file...
    return true;
}
```

## Threading and Concurrency

### Main Thread UI Pattern

Keep UI operations on the main thread:

```cpp
// Background work with main thread UI updates
std::thread worker([this]() {
    // Do background work...
    
    // Schedule UI update on main thread
    mainThreadQueue.push([this, result]() {
        updateUI(result);
    });
});
```

### Resource Access Safety

Ensure thread-safe access to shared resources:

```cpp
// Use appropriate synchronization for shared resources
std::lock_guard<std::mutex> lock(resourceMutex);
// Access shared resource safely
```

## Utility Function Standards

### Always Use Mosaic Utilities Over Standard Library Functions

Prefer Mosaic's utility functions over direct standard library equivalents for consistent behavior and safety:

```cpp
// ✅ Preferred - Mosaic utilities with proper safety handling
std::string text = "Hello World";
std::string lower = StringUtilities::toLower(text);
std::string upper = StringUtilities::toUpper(text);
std::string trimmed = StringUtilities::trim(text);

// File operations
std::string ext = FileUtilities::getFileExtension(filePath);
std::string size = FileUtilities::formatFileSize(fileSize);

// Mathematical operations
float radians = MathUtilities::DegreesToRadians(degrees);
float degrees = MathUtilities::RadiansToDegrees(radians);

// Text validation
bool validUtf8 = TextUtilities::isValidUtf8(data, length);
bool isEmoji = TextUtilities::isEmojiString(text);
```

```cpp
// ❌ Avoid - direct standard library usage
std::string text = "Hello World";
std::transform(text.begin(), text.end(), text.begin(), ::tolower);  // Unsafe with non-ASCII
std::transform(text.begin(), text.end(), text.begin(), ::toupper);  // Unsafe with non-ASCII

// Missing proper unsigned char casting
char lower = std::tolower(c);  // Undefined behavior for negative char values
char upper = std::toupper(c);  // Undefined behavior for negative char values
```

### Available Mosaic Utilities

- **StringUtilities**: `toLower()`, `toUpper()`, `trim()`, `equalsIgnoreCase()`, `containsIgnoreCase()`
- **TextUtilities**: `isValidUtf8()`, `isEmojiString()`, UTF-8 validation
- **FileUtilities**: `getFileExtension()`, `formatFileSize()`, `formatDateTime()`
- **MathUtilities**: `DegreesToRadians()`, `RadiansToDegrees()`, mathematical constants
- **ImageUtilities**: `loadImageFromFile()`, `createGLTexture()`, `isFormatSupported()`
- **ViewUtilities**: `openSettingsCategory()` and other UI helpers
- **InputUtilities**: Input handling and validation functions

### Rationale

- **Safety**: Mosaic utilities handle edge cases like unsigned char casting for character functions
- **Consistency**: Uniform behavior across the entire codebase
- **Robustness**: Built-in error handling and validation
- **Maintainability**: Centralized implementation makes changes easier
- **Unicode safety**: Proper handling of non-ASCII characters

When you need functionality that might be available in the standard library, first check if a Mosaic utility provides it. If not, consider adding it to the appropriate utility class rather than using standard library functions directly throughout the codebase.

## Default and Delete Member Functions

### Use Mosaic Macros for Special Member Functions

Prefer the Mosaic utility macros from `Mosaic/Core/Common.hpp` when managing special member functions:

```cpp
#include "Mosaic/Core/Common.hpp"

// Preferred - use Mosaic macros
class ResourceManager final
{
public:
    explicit ResourceManager(std::string name);
    ~ResourceManager() = default;
    
    // Use macros for common patterns
    MOSAIC_NON_COPYABLE(ResourceManager);
    
private:
    std::string resourceName;
};

class ServiceInterface
{
public:
    // Use for interface classes
    MOSAIC_INTERFACE(ServiceInterface);
    
    virtual void process() = 0;
};

class UtilityClass final
{
    // Use for static utility classes
    MOSAIC_STATIC_CLASS(UtilityClass);
    
public:
    static void performOperation();
};
```

### Available Mosaic Macros

- **`MOSAIC_NON_COPYABLE(ClassName)`** - Deletes copy constructor and copy assignment
- **`MOSAIC_NON_MOVABLE(ClassName)`** - Deletes move constructor and move assignment  
- **`MOSAIC_NON_COPYABLE_NON_MOVABLE(ClassName)`** - Deletes both copy and move operations
- **`MOSAIC_INTERFACE(ClassName)`** - Provides virtual destructor for interface classes
- **`MOSAIC_STATIC_CLASS(ClassName)`** - Makes class non-instantiable for utility classes
- **`MOSAIC_DEFAULT_COPYABLE_MOVABLE(ClassName)`** - Defaults default ctor, dtor, copy/move ctor and assignment
- **`MOSAIC_COPYABLE_MOVABLE_NO_DEFAULT_CTOR(ClassName)`** - Defaults copy/move operations but deletes default constructor

```cpp
// Value-like types should default all special members
class Vector final
{
    MOSAIC_DEFAULT_COPYABLE_MOVABLE(Vector);
    // fields ...
};

// Types that require construction parameters but are copyable/movable
class Error final
{
    MOSAIC_COPYABLE_MOVABLE_NO_DEFAULT_CTOR(Error);
    
    explicit Error(String message);
    
private:
    String message;
};
```

### Manual Declaration When Macros Don't Fit

Only manually declare special member functions when the macros don't meet your needs:

```cpp
// When you need custom behavior, write manually
class CustomResource final
{
public:
    explicit CustomResource(Resource* res);
    ~CustomResource(); // Custom cleanup needed
    
    // Custom move semantics
    CustomResource(CustomResource&& other);
    CustomResource& operator=(CustomResource&& other);
    
    // Explicitly delete copy operations
    CustomResource(CustomResource const&) = delete;
    CustomResource& operator=(CustomResource const&) = delete;
};
```

**Rationale**: Mosaic macros provide consistent, tested implementations of common patterns, reduce boilerplate code, and ensure compliance with project standards. They also make intent clearer and reduce the chance of accidentally missing required declarations.

This document will evolve as new patterns emerge in the Mosaic codebase. When adding new functionality, follow these established patterns for consistency and maintainability.
