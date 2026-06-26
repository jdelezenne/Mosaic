# C++ Coding Guidelines

This document contains general C++ programming guidelines and best practices used throughout the Mosaic project. For Mosaic-specific patterns and conventions, see [PROJECT_GUIDELINES.md](PROJECT_GUIDELINES.md).

## Naming Conventions

### Naming Style Summary

Follow these naming conventions consistently across the codebase:

- **Classes/Types**: `PascalCase`
- **Functions/Methods**: `camelCase`  
- **Variables**: `camelCase` (both local and member variables)
- **Constants**: `PascalCase` (NOT ALL_CAPS)
- **Enums**: `PascalCase` for both enum names and values
- **Namespaces**: `PascalCase`
- **Macros**: `ALL_CAPS` with `MOSAIC_` prefix

```cpp
// Classes and types
class FileManager final { };
struct ApplicationSettings { };
enum class SettingType { Boolean, Integer, Float };

// Functions and variables
void processInput();
bool showAboutDialog = false;
std::string filePath;

// Constants - use PascalCase, NOT ALL_CAPS
namespace MathUtilities 
{
    constexpr float Pi = 3.14159265358979323846f;
    constexpr float DegToRad = Pi / 180.0f;
    constexpr float RadToDeg = 180.0f / Pi;
}

// Macros (only exception to ALL_CAPS rule)
#define MOSAIC_NON_COPYABLE(ClassName) // ...
```

### Variable and Parameter Naming Guidelines

#### No Prefixes for Member Variables

Do not use prefixes like `m_`, `_`, or Hungarian notation for member variables:

```cpp
class Example
{
private:
    // Preferred - clean camelCase
    std::string filePath;
    bool isInitialized;
    int windowWidth;
    std::vector<FileInfo> currentFiles;
    
    // Avoid prefixes or Hungarian notation
    std::string m_filePath;        // Avoid m_ prefix
    std::string _filePath;         // Avoid underscore prefix
    std::string strFilePath;       // Avoid Hungarian notation
    bool bIsInitialized;          // Avoid type prefixes
};
```

#### Descriptive Variable Names

Use clear, descriptive names that express intent:

```cpp
// Preferred - clear intent
bool showAboutDialog = false;
bool initializationComplete = false; 
std::string commandSearchText;
int windowPosX = 0;
int windowPosY = 0;
ImGuiID dockSpaceID = 0;

// Avoid - unclear or abbreviated names
bool flag = false;         // What flag?
bool init = false;         // Initialized what?
std::string txt;          // What text?
int x = 0, y = 0;         // Position of what?
ImGuiID id = 0;          // ID of what?
```

#### Parameter Naming

Function parameters should use the same camelCase convention:

```cpp
// Preferred - descriptive parameters
void openPath(std::string const& path);
void setSettings(ApplicationSettings const& value);
void navigateToPath(std::string const& path);
bool shouldShowFile(FileInfo const& file) const;
void renderMaterialProperty(char const* name, std::string const& value);

// Avoid - unclear parameter names
void openPath(std::string const& p);      // What is 'p'?
void setSettings(ApplicationSettings const& s);  // What is 's'?
void process(Data const& d);              // What is 'd'?
```

#### Expressive Naming Principle

- Favor clear, expressive names over brevity for variables and functions
- Avoid abbreviations unless they are well-established in the domain
- Functions/methods should be verbs or verb phrases; variables should be nouns or noun phrases

### Never Use ALL_CAPS for Constants

**Important**: We do not use `ALL_CAPS` naming for constants. Use `PascalCase` instead:

```cpp
// Preferred
constexpr float Pi = 3.14159f;
constexpr int MaxRetries = 5;
constexpr char DefaultFileName[] = "untitled.txt";

// Avoid (legacy style that needs refactoring)
constexpr float PI = 3.14159f;
constexpr int MAX_RETRIES = 5;
constexpr char DEFAULT_FILE_NAME[] = "untitled.txt";
```

**Note**: Some existing code may still use ALL_CAPS constants from earlier development. These should be gradually refactored to use `PascalCase` naming to maintain consistency with our current standards.

### Boolean Function Naming

Functions returning `bool` should have names that clearly indicate their purpose:

```cpp
// Good - clear intent
bool initializeWindow();
bool shouldShowFile(FileInfo const& file) const;
bool hasDefaultToolViews() const;
bool isInitialized() const;
bool matchesFilter(FileInfo const& file, std::string const& filter) const;

// Avoid - ambiguous intent
bool window();
bool file();
bool toolViews();
bool initialized();
```

## Project Types and Container Helpers

### Prefer Mosaic Types Over std:: Variants

Use Mosaic project aliases/types in internal code and APIs: `String`, `StringView`, `Vector<T>`, `Optional<T>`, `Result<T, E>`, etc., instead of `std::string`, `std::string_view`, `std::vector<T>`, `std::optional<T>`, or `std::expected`.

```cpp
// Preferred
String name;
StringView path;
Vector<int> ids;
Optional<User> maybeUser;
Result<User, LoadError> loaded = loadUser(userId);

// Avoid (in project-facing code)
std::string name;
std::string_view path;
std::vector<int> ids;
std::optional<User> maybeUser;
std::expected<User, LoadError> loaded;
```

Convert to/from standard library types only at external boundaries (third‑party/system APIs). Keep internal APIs and data structures on Mosaic types for consistency and portability.

### Prefer Helper Methods Over Verbose STL Idioms

Use container helpers like `.contains()` instead of iterator comparisons such as `find(...) != end()`.

```cpp
// Preferred
if (users.contains(userId))
{
    // ...
}

// Avoid
if (users.find(userId) != users.end())
{
    // ...
}
```

## Code Formatting

### Opening Braces on New Line

Always place opening braces on a new line:

```cpp
// Preferred
if (condition)
{
    doSomething();
}

class MyClass
{
public:
    void method()
    {
        // implementation
    }
};

// Avoid
if (condition) {
    doSomething();
}
```

### Always Use Braces for Control Statements

Even for single-statement blocks, always use braces:

```cpp
// Preferred
if (condition)
{
    doSomething();
}

// Avoid
if (condition)
    doSomething();
```

**This includes early returns and other single-statement control flows:**

```cpp
// Preferred - early returns with braces
if (resolved || rejected)
{
    return;
}

if (!isValid)
{
    return false;
}

// Avoid - early returns without braces
if (resolved || rejected)
    return;

if (!isValid)
    return false;
```

### Add a Blank Line Between a Closing Block and the Next Statement

Insert one empty line after a closing brace `}` of a block before the next non-brace statement. This improves readability and visually separates scopes.

```cpp
// Preferred
if (settings == nullptr)
{
    return;
}

int retries = 0;

while (retries < 3)
{
    // ...
}

doSomething();
```

```cpp
// Avoid
if (settings == nullptr)
{
    return;
}
int retries = 0;  // Missing blank line above
while (retries < 3)
{
    // ...
}
doSomething();    // Missing blank line above
```

### Avoid Blank Lines Between Declaration and Immediate Use

Keep a variable declaration directly adjacent to the immediately following control statement that uses it (no blank line between them). Still keep a single blank line after the preceding closing brace, per the rule above.

```cpp
// Preferred
if (!isValid)
{
    return;
}

int count = 0;
for (int i = 0; i < n; ++i)
{
    // ...
}
```

```cpp
// Avoid
if (!isValid)
{
    return;
}
int count = 0;
for (int i = 0; i < n; ++i)
{
    // ...
}
```

**Rationale**: Minimizes vertical whitespace within a tightly coupled sequence and makes the declaration’s purpose obvious by proximity.

### Flag Combinations Must Have Each Flag on Separate Lines

When combining multiple flags with the bitwise OR operator (`|`), place each flag on its own line:

```cpp
// Preferred - each flag on separate line
ImGuiWindowFlags flags = ImGuiWindowFlags_AlwaysAutoResize |
                         ImGuiWindowFlags_NoSavedSettings |
                         ImGuiWindowFlags_NoMove;

OpenFlags fileFlags = OpenFlags_ReadOnly |
                      OpenFlags_Binary |
                      OpenFlags_NoCache;
```

```cpp
// Avoid - multiple flags on same line
ImGuiWindowFlags flags = ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings;
OpenFlags fileFlags = OpenFlags_ReadOnly | OpenFlags_Binary | OpenFlags_NoCache;
```

**Rationale**: Placing each flag on its own line improves readability, makes it easier to add/remove flags during development, and provides clearer diffs in version control when flags are modified.

### Switch Statement Formatting

Format switch statements with proper spacing and indentation:

```cpp
// Preferred - clean switch formatting
switch (messageType)
{
    case MessageType::Error:
        handleError();
        break;
        
    case MessageType::Warning:
        handleWarning();
        break;
        
    case MessageType::Info:
        handleInfo();
        break;
        
    default:
        handleDefault();
        break;
}
```

**Requirements**:
- Opening brace on new line after `switch`
- Each `case` aligned with `switch` keyword
- Statement block indented after `case`
- Always include `break;` statements
- Add blank line between cases for readability
- Always include `default` case when appropriate

### Always Use Trailing Commas

Always include a trailing comma after the last element in enums, arrays, and initializer lists:

```cpp
// Preferred - trailing commas for enums
enum class FileType
{
    Text,
    Binary,
    Image,
    Archive,    // Trailing comma required
};

enum class LogLevel
{
    Debug,
    Info,
    Warning,
    Error,      // Trailing comma required
};

// Preferred - trailing commas for arrays and initializers
std::vector<std::string> extensions = {
    ".txt",
    ".cpp",
    ".hpp",
    ".json",    // Trailing comma required
};

std::array<int, 4> values = {
    10,
    20,
    30,
    40,         // Trailing comma required
};

// Preferred - trailing commas for struct initialization
ViewConfig config = {
    .width = 800,
    .height = 600,
    .fullscreen = false,    // Trailing comma required
};
```

```cpp
// Avoid - missing trailing commas
enum class FileType
{
    Text,
    Binary,
    Image,
    Archive     // Missing trailing comma
};

std::vector<std::string> extensions = {
    ".txt",
    ".cpp",
    ".hpp",
    ".json"     // Missing trailing comma
};
```

**Rationale**: Trailing commas make it easier to add, remove, or reorder elements without having to modify adjacent lines. This results in cleaner diffs in version control, reduces merge conflicts, and makes code maintenance more efficient. The practice is widely adopted in modern C++ codebases and supported by all major compilers.

### Header Guard Standards

All header files must use `#pragma once` instead of traditional include guards:

```cpp
// Preferred - always start headers with this
#pragma once

// Your includes and declarations follow...
#include "Mosaic/Core/Common.hpp"
```

```cpp
// Avoid - traditional include guards
#ifndef HEADER_NAME_HPP  // Never use this approach
#define HEADER_NAME_HPP
// ... content ...
#endif
```

**Rationale**: `#pragma once` is simpler, less error-prone, and avoids issues with duplicate guard names across the project.

### File Extension Standards

Always use `.hpp` for C++ header files instead of `.h`:

```cpp
// Preferred - C++ header extension
#include "Mosaic/Core/ServiceLocator.hpp"
#include "Mosaic/UI/Views/FileView.hpp"
#include "MyClass.hpp"

// Avoid - C-style header extension
#include "MyClass.h"        // Avoid for C++ headers
#include "ServiceLocator.h"  // Avoid for C++ headers
```

**Exception**: Only use `.h` for pure C libraries or when interfacing with C code:
```cpp
// Acceptable for C libraries
#include <stdio.h>
#include <stdlib.h>
```

**Rationale**: Using `.hpp` clearly identifies C++ headers and distinguishes them from C headers. This improves tooling support, makes the codebase more self-documenting, and follows modern C++ conventions.

### Pointer and Reference Declaration Style

Attach `*` and `&` to the type, not the variable name:

```cpp
// Preferred - attach to type
std::string* pointer;
std::string& reference;
char const* constPointer;
FileInfo const& fileRef;

// Avoid - attach to variable name
std::string *pointer;
std::string &reference;
char const *constPointer;
```

**Rationale**: Attaching to the type emphasizes that `std::string*` is the complete type, making declarations clearer and more consistent with the type system.

## C++ Include Order Convention

All C++ source files (`.cpp` and `.hpp`) must follow this include order:

### 1. Mosaic Project Includes
Project-specific headers using quotes and **always relative to module root**:
```cpp
#include "Mosaic/Core/ServiceLocator.hpp"
#include "Mosaic/UI/Views/FileView.hpp"
```

**Important**: Always use paths relative to the module root, never local relative paths:

```cpp
// ✅ Correct - relative to module root
#include "Mosaic/Core/LogService.hpp"
#include "Mosaic/Data/Scene.hpp"
#include "Mosaic/Providers/FreeTypeFontProvider.hpp"

// ❌ Incorrect - local relative paths
#include "LogService.hpp"
#include "Scene.hpp" 
#include "FreeTypeFontProvider.hpp"
```

This ensures consistent, unambiguous include paths throughout the entire project.

### 2. Standard Library Includes  
Standard C++ library headers using angle brackets:
```cpp
#include <algorithm>
#include <filesystem>
#include <memory>
#include <vector>
```

### 3. Platform-Specific Includes
Conditional platform includes:
```cpp
#if defined(_WIN32)
#include <objbase.h>
#endif
```

### 4. External Library Includes
Third-party library headers using angle brackets:
```cpp
#include <GLFW/glfw3.h>
#include <imgui.h>
```

When a third-party library has multple headers, separate it from the other libraries:
```cpp
#include <GLFW/glfw3.h>

#include <imgui.h>
#include <imgui_impl_opengl3.h>
```

## Important Notes

- **Line feeds required**: Each section must be separated by an empty line so clang-format can reorder them independently
- **Alphabetical within sections**: Headers within each section should be alphabetically sorted
- **Our `.clang-format` configuration**: The `IncludeBlocks: Preserve` setting maintains our section separations

## Example

```cpp
#pragma once

// 1. Mosaic includes (always relative to module root)
#include "Mosaic/Application.hpp"
#include "Mosaic/Core/ServiceLocator.hpp"
#include "Mosaic/UI/Views/FileView.hpp"

// 2. Standard library
#include <algorithm>
#include <filesystem>
#include <memory>

// 3. Platform-specific
#if defined(_WIN32)
#include <objbase.h>
#endif

// 4. External libraries
#include <GLFW/glfw3.h>
#include <imgui.h>
```

This convention ensures consistent, maintainable code and leverages clang-format's ability to automatically sort includes within each preserved block.

## Class Design

### Always Use `final` Unless Inheritance is Intended

Mark classes as `final` unless you explicitly want them to be used as base classes:

```cpp
// Preferred - class is not intended for inheritance
class DataProcessor final
{
public:
    void process(const std::string& data);
};

// Only when inheritance is explicitly intended
class BaseProvider
{
public:
    virtual ~BaseProvider() = default;
    virtual void provide() = 0;
};

class ConcreteProvider final : public BaseProvider
{
public:
    void provide() override;
};
```

**Rationale**: Using `final` makes the design intent explicit, prevents unintended inheritance, and can enable compiler optimizations by avoiding virtual dispatch overhead.

### Constructor Member Initialization Lists

Format constructor member initialization lists with clear indentation and alignment:

```cpp
// Preferred - each member on separate line with consistent indentation
MyClass::MyClass(std::string name, int value, bool enabled)
    : memberName(std::move(name))
    , memberValue(value)
    , isEnabled(enabled)
{
    // constructor body
}

// For single member initialization
MyClass::MyClass(std::string name)
    : memberName(std::move(name))
{
    // constructor body
}
```

```cpp
// Avoid - inconsistent formatting
MyClass::MyClass(std::string name, int value, bool enabled) : memberName(std::move(name)), memberValue(value),
    isEnabled(enabled)
{
    // constructor body
}

// Avoid - cramped formatting
MyClass::MyClass(std::string name, int value) : memberName(name), memberValue(value) {}
```

**Requirements**:
- First member initializer starts on new line with 4-space indentation
- Subsequent members aligned with comma-first style (`, memberName`)
- Each member initialization on its own line
- Always include constructor body braces, even if empty

**Rationale**: This format makes initialization lists highly readable, easy to modify, and produces clear diffs when members are added or removed. The comma-first alignment makes missing commas more obvious.

## Class Member Ordering

Within class definitions, organize members in this order:

1. **Fields** (member variables)
2. **Constructors and Destructors**
3. **Functions** (member functions)
4. **Operators**

Within each category, order by:
1. **Static members** first
2. **Instance members** second

```cpp
class Example
{
private:
    // 1. Fields
    static int staticFieldCount;
    int instanceField;

public:
    // 2. Constructors/Destructors
    static Example create();
    Example();
    ~Example();

    // 3. Functions
    static void staticMethod();
    void instanceMethod();

    // 4. Operators
    static bool operator==(const Example& lhs, const Example& rhs);
    Example& operator=(const Example& other);
};
```

## Documentation Comments

### Use Doxygen Style with `///` and `@`

Use triple-slash comments with `@` parameters for documentation:

```cpp
/// @brief Brief description of the function
/// @param input The input parameter description
/// @return Description of return value
int processData(const std::string& input);

// Avoid using ! style
/*! 
 * \brief Brief description
 * \param input The input parameter
 */
```

### Never Use Decorative Comment Separators

Do not use decorative comment separators or ASCII art in code:

```cpp
// Preferred - clean, descriptive comments
// Window management functions
GLFWwindow* window = nullptr;
int windowPosX = 0;
int windowPosY = 0;

// Application state
ApplicationSettings settings;
bool initializationComplete = false;

// Avoid - decorative separators and ASCII art
// ================================
// Window management functions
// ================================
GLFWwindow* window = nullptr;

//******************************************
// Application state  
//******************************************
ApplicationSettings settings;

//////////////////////////////////////////
// Don't use this style either
//////////////////////////////////////////
bool initializationComplete = false;
```

**Rationale**: Decorative comment separators create visual noise, are harder to maintain, and don't provide additional value over clean, descriptive comments. They also break consistency with modern code formatting tools.

## Const Ordering

### Use "East Const" Style

Always place `const` after the type ("East const" style) rather than before:

```cpp
// Preferred - East const
std::string const& getName() const;
std::vector<FileInfo> const& getFiles();
char const* getText();
std::function<void()> const& callback;
std::string const filePath = "example.txt";

// Avoid - West const
const std::string& getName() const;
const std::vector<FileInfo>& getFiles();
const char* getText();
const std::function<void()>& callback;
const std::string filePath = "example.txt";
```

**Rationale**: East const provides more consistent reading from left to right (type → const qualifier → reference/pointer), and reduces confusion when dealing with pointer types (e.g., `char const*` vs `const char*` vs `char* const`).

**Note**: Apply East const consistently throughout the codebase, including when working with C library functions. There are no compatibility requirements preventing East const usage.

## Enum Usage

### Always Use `enum class` Over Plain `enum`

Use scoped enumerations (`enum class`) instead of unscoped enumerations (`enum`):

```cpp
// Preferred
enum class SettingType
{
    Boolean,
    Integer,
    Float,
    String
};

enum class ViewMode
{
    List,
    Icons,
    Details
};

// Avoid unscoped enums
enum LogLevel {  // Avoid
    DEBUG,
    INFO,
    ERROR
};
```

**Rationale**: `enum class` provides type safety, prevents implicit conversions, and avoids namespace pollution. Values must be explicitly scoped (`SettingType::Boolean`) which makes code more readable and prevents naming conflicts.

## String Handling

### Prefer `std::string::data()` over `c_str()`

When you need a `const char*` from a `std::string`, use `data()` instead of `c_str()`:

```cpp
// Preferred
std::string str = "hello";
const char* ptr = str.data();

// Avoid
const char* ptr = str.c_str();
```

**Rationale**: Both `c_str()` and `data()` return null-terminated strings in C++11 and later, but `data()` more clearly expresses the intent of accessing the underlying character array without implying legacy C compatibility concerns.

## Error Handling

### Use Early Returns with Logging

Follow the consistent pattern of checking for failure, logging the error, and returning immediately:

```cpp
// Preferred pattern
bool initializeComponent()
{
    if (!initializeSubsystem())
    {
        // Logging handled by project-specific guidelines
        return false;
    }
    
    if (!configureSettings())
    {
        // Logging handled by project-specific guidelines  
        return false;
    }
    
    return true;
}
```

### Value and Error Semantics

#### Prefer `Optional<T>` Over Magic/Sentinel Values

Do not use sentinel values like `-1`, `nullptr`, empty strings, or special enum members to indicate absence. When a result can be legitimately absent without constituting an error, return `Optional<T>`.

```cpp
// Preferred
Optional<size_t> findIndex(Vector<String> const& haystack, StringView needle);

// Avoid (sentinel value)
ssize_t findIndex(Vector<String> const& haystack, StringView needle); // returns -1 on miss
```

#### Prefer `Result<T, E>` For Operations That Can Fail

When an operation can fail with an error, return `Result<T, E>` instead of `std::expected`/`std::unexpected`, tuples/pairs, `bool` with out-parameters, or throwing exceptions for routine errors. Choose a concrete error type `E` (enum or struct) that conveys actionable information.

```cpp
// Preferred
enum class LoadError
{
    NotFound,
    PermissionDenied,
    InvalidFormat,
};

Result<User, LoadError> loadUser(UserId id);

// Avoid
bool loadUser(UserId id, User& out);                    // bool + out-parameter
std::tuple<User, ErrorCode> loadUser(UserId id);        // tuple return
std::pair<bool, User> loadUser(UserId id);              // pair return
std::expected<User, LoadError> loadUser(UserId id);     // prefer project Result<T,E>
```

Use `Optional<T>` only when absence is not an error; use `Result<T, E>` when failure needs to report why. Convert to external types only at integration boundaries.

## Struct Initialization

### Prefer Designated Initializers for Multi-Field Structs

When initializing a struct with more than one field, use designated initializers with the `.field` syntax instead of sequential assignment:

```cpp
// Preferred - designated initializer syntax
ViewType type =
{
    .title = "My View",
    .icon = "📊"
};

// Avoid - sequential assignment for multiple fields
ViewType type;
type.title = "My View";
type.icon = "📊";
```

**Exception**: For single-field initialization, either style is acceptable:

```cpp
// Both acceptable for single field
ViewType type;
type.title = "My View";

// Or
ViewType type = { .title = "My View" };
```

**Rationale**: Designated initializers make the initialization intent more explicit, are less error-prone when struct fields are reordered, and provide better compiler diagnostics for missing or incorrect field assignments.

## Function Types

### Template Parameter Formatting

Always use `typename` instead of `class` for template parameters:

```cpp
// Preferred - use typename
template<typename T>
constexpr T square(T const& value)
{
    return value * value;
}

template<typename T, typename U>
class Container final
{
    // ...
};
```

```cpp
// Avoid - using class keyword
template<class T>              // Avoid
constexpr T square(T const& value);

template<class T, class U>     // Avoid  
class Container final;
```

**Rationale**: `typename` is more explicit about the fact that the parameter represents a type name, making the template declaration clearer and more consistent.

### Auto Usage Guidelines

Use `auto` only in specific, well-defined situations:

```cpp
// Preferred - auto for templates and lambdas only
template<typename T>
void processContainer(T const& container)
{
    auto it = container.begin();    // Template-dependent type
    auto lambda = [this](int x) { return x * 2; }; // Lambda type
}

// Also acceptable in templates when type is complex or dependent
template<typename Container>
void algorithm(Container const& c)
{
    auto result = std::find_if(c.begin(), c.end(), predicate);
}
```

```cpp
// Avoid - auto for simple, clear types
auto filename = getFilename();        // Should be: std::string filename = ...
auto count = calculateCount();        // Should be: int count = ...
auto settings = getSettings();        // Should be: Settings const& settings = ...
```

**Rationale**: Restricting `auto` to templates and lambdas maintains type clarity in most code while still providing benefits where type names are complex, compiler-dependent, or lambda-generated.

#### Prefer Plain `auto` Over `auto*` for Pointer Initializers

When the initializer is a pointer, prefer `auto` instead of `auto*`. The pointer is deduced from the initializer, and writing `*` is redundant.

```cpp
// Avoid - redundant pointer declarator
auto* window = glfwGetCurrentContext();
auto* data = buffer.data();

// Preferred - pointer type is deduced
auto window = glfwGetCurrentContext();
auto data = buffer.data();

// Avoid - redundant const pointer declarator
auto const* text = str.data();

// Preferred - deduces char const*
auto text = str.data();
```

**Rationale**: Using plain `auto` keeps declarations uniform and avoids unnecessary declarators while preserving exact pointer types through deduction.

### Virtual Function Override Requirements

Always use `override` for virtual function implementations:

```cpp
// Preferred - always use override
class Derived : public Base
{
public:
    void method() override;        // Required, not optional
    ~Derived() override = default; // Required for virtual destructors
    
protected:
    bool validate(Data const& data) const override;
};
```

```cpp
// Avoid - missing override specifier
class Derived : public Base
{
public:
    void method();           // Missing override - dangerous
    ~Derived() = default;    // Missing override
};
```

**Rationale**: `override` prevents subtle bugs when base class signatures change and makes inheritance relationships explicit. It's mandatory, not optional.

### Namespace Formatting

Format nested namespaces clearly:

```cpp
// Preferred - C++17 nested namespace syntax
namespace Mosaic::UI
{
    // content
}

// For older compilers, use traditional nesting
namespace Mosaic
{
namespace UI  
{
    // content
}
}
```

**Rationale**: Clear namespace formatting improves code organization and readability. Prefer the C++17 syntax when available for brevity.

### Forward Declaration Standards

Use forward declarations in headers to reduce compile times:

```cpp
// Preferred - forward declarations in header
#pragma once

// Forward declarations
class FileService;
class WindowManager; 
class ApplicationSettings;

class MyClass final
{
private:
    std::unique_ptr<FileService> fileService;    // Pointer types work with forward declarations
    WindowManager* windowManager;                // Non-owning pointer
    
public:
    void configure(ApplicationSettings const& settings); // Reference parameter
};
```

```cpp
// Avoid - unnecessary includes when forward declaration suffices
#include "FileService.hpp"        // Only include when definition is needed
#include "WindowManager.hpp"      // Forward declaration is sufficient  
#include "ApplicationSettings.hpp" // for pointers, references, and parameters
```

**Rationale**: Forward declarations significantly reduce compilation dependencies and build times. Only include full headers when you need the complete type definition.

### Always Define Type Aliases for `std::function`

When using `std::function`, always define a type alias with `using` and include a descriptive comment:

```cpp
// Preferred - clear type alias with comment
/// @brief Callback function for processing file selections
using FileSelectionCallback = std::function<void(std::string const& filePath)>;

/// @brief Validation function that returns true if input is valid
using ValidationFunction = std::function<bool(std::string const& input)>;

/// @brief Event handler for UI state changes
using StateChangeHandler = std::function<void(ApplicationState const& newState)>;

// Usage
void setFileSelectionCallback(FileSelectionCallback callback);
ValidationFunction getValidator() const;
```

```cpp
// Avoid - direct std::function usage without alias
void setCallback(std::function<void(std::string const&)> callback);  // Hard to read
std::function<bool(std::string const&)> getValidator() const;        // Unclear purpose
```

**Rationale**: Type aliases for `std::function` provide **named arguments** - the alias name acts as a self-documenting parameter that clearly indicates the callback's purpose. This improves code readability, makes function signatures cleaner, and provides a single place to document the callback's behavior. They also make refactoring easier if the function signature needs to change.

### Never Use `noexcept` Specifier

Do not use the `noexcept` specifier on function declarations:

```cpp
// Preferred - no exception specification
void processData(std::string const& input);
bool initializeSystem();
std::string getName() const;

// Avoid - noexcept specifier
void processData(std::string const& input) noexcept;  // Avoid
bool initializeSystem() noexcept;                     // Avoid  
std::string getName() const noexcept;                 // Avoid
```

**Rationale**: We avoid `noexcept` to maintain consistency across the codebase and reduce complexity in function signatures. Exception specifications can make code harder to maintain and may limit future flexibility in implementation changes.

## Forbidden C++ Practices

### Never Use `using namespace std;`

Do not import the entire `std` namespace:

```cpp
// Avoid - namespace pollution
using namespace std;
string text = "hello";
vector<int> numbers;

// Preferred - explicit namespace usage
std::string text = "hello";
std::vector<int> numbers;
```

**Rationale**: `using namespace std;` pollutes the global namespace, can cause naming conflicts, and makes code less explicit about which namespace symbols come from.

### Never Use C-Style Casts

Use explicit C++ cast operators instead of C-style casts:

```cpp
// Avoid - C-style casts
int* ptr = (int*)somePointer;
float value = (float)someInt;
BaseClass* base = (BaseClass*)derivedPtr;

// Preferred - explicit C++ casts
int* ptr = static_cast<int*>(somePointer);
float value = static_cast<float>(someInt);
BaseClass* base = static_cast<BaseClass*>(derivedPtr);
```

**Rationale**: C++ cast operators are safer, more explicit about intent, and easier to search for in code. They provide compile-time checking and make the type of cast being performed clear.

### Never Use `#define` for Constants

Use `constexpr` variables instead of preprocessor macros for constants:

```cpp
// Avoid - #define for constants
#define MAX_SIZE 100
#define PI 3.14159
#define DEFAULT_NAME "untitled"

// Preferred - constexpr constants
constexpr int MaxSize = 100;
constexpr float Pi = 3.14159f;
constexpr char const DefaultName[] = "untitled";
```

**Rationale**: `constexpr` constants are type-safe, respect C++ scoping rules, work with debuggers, and don't suffer from macro expansion issues.

### Never Use `NULL`, Always Use `nullptr`

Use the type-safe null pointer literal:

```cpp
// Avoid - NULL macro
char* ptr = NULL;
if (ptr == NULL) { }

// Preferred - nullptr
char* ptr = nullptr;
if (ptr == nullptr) { }
```

**Rationale**: `nullptr` is type-safe and doesn't have the ambiguity issues that `NULL` (which is typically defined as `0`) can have in overload resolution.

### Never Use `typedef`, Always Use `using`

Use `using` declarations for type aliases:

```cpp
// Avoid - typedef
typedef std::vector<std::string> StringList;
typedef std::function<void(int)> CallbackType;

// Preferred - using alias
using StringList = std::vector<std::string>;
using CallbackType = std::function<void(int)>;
```

**Rationale**: `using` declarations have clearer syntax, work better with templates, and are more consistent with modern C++ style.

### Never Use Raw `new`/`delete`

Use smart pointers or stack allocation instead of manual memory management:

```cpp
// Avoid - raw new/delete
MyClass* obj = new MyClass();
delete obj;

MyClass* arr = new MyClass[10];
delete[] arr;

// Preferred - smart pointers or stack allocation
auto obj = std::make_unique<MyClass>();
std::vector<MyClass> arr(10);

// For stack allocation when lifetime is clear
MyClass obj;
```

**Rationale**: Raw `new`/`delete` is error-prone and can lead to memory leaks, double-deletion, and exception safety issues. Smart pointers provide automatic cleanup and clear ownership semantics.

### Always Use `explicit` for Single-Parameter Constructors

Prevent unintended implicit conversions:

```cpp
// Avoid - implicit conversion constructors
class MyClass
{
public:
    MyClass(int value);           // Allows implicit conversion
    MyClass(std::string name);    // Allows implicit conversion
};

// Preferred - explicit constructors
class MyClass
{
public:
    explicit MyClass(int value);
    explicit MyClass(std::string name);
};
```

**Rationale**: `explicit` constructors prevent accidental implicit conversions that can lead to subtle bugs and unexpected behavior.

### Never Use C-Style Arrays

Use `std::array` for fixed-size arrays or `std::vector` for dynamic arrays:

```cpp
// Avoid - C-style arrays
int arr[10];
char buffer[256];
int* dynamicArr = new int[size];  // Also violates raw new/delete rule

// Preferred - modern alternatives
std::array<int, 10> arr;
std::array<char, 256> buffer;
std::vector<int> dynamicArr(size);
```

**Rationale**: C-style arrays don't carry size information, are prone to buffer overruns, and don't work well with STL algorithms. Modern alternatives are safer and more feature-rich.

### Never Use `goto` Statements

Use structured control flow instead of `goto`:

```cpp
// Avoid - goto usage
void processData()
{
    if (error) goto cleanup;
    // ... code ...
cleanup:
    releaseResources();
}

// Preferred - structured control flow
void processData()
{
    if (error)
    {
        releaseResources();
        return;
    }
    // ... code ...
    releaseResources();
}
```

**Rationale**: `goto` makes code flow difficult to follow and reason about. Structured control flow with early returns, loops, and functions is clearer and less error-prone.

### Never Use Global Variables

Avoid global state in favor of dependency injection or controlled access patterns:

```cpp
// Avoid - global state
int globalCounter = 0;
std::string globalPath;

// Preferred - dependency injection or controlled access
class Configuration final
{
public:
    static Configuration& instance();
    int getCounter() const;
    void setCounter(int value);
    
private:
    int counter = 0;
};
```

**Rationale**: Global variables create hidden dependencies, make testing difficult, and can lead to race conditions in multithreaded code. Controlled access patterns make dependencies explicit and code more testable.

### Never Use `const_cast` or `reinterpret_cast`

These dangerous cast operations should be avoided:

```cpp
// Avoid - dangerous casts
char* mutableStr = const_cast<char*>(constString);
int* intPtr = reinterpret_cast<int*>(voidPtr);

// Preferred - redesign to avoid const removal or use proper alternatives
// For const_cast: redesign API to not require const removal
// For reinterpret_cast: use static_cast or proper type design
void* voidPtr = static_cast<void*>(typedPtr);
```

**Rationale**: `const_cast` violates const-correctness and can lead to undefined behavior. `reinterpret_cast` performs unsafe type punning that can break with compiler optimizations and is not portable.

### Never Use Function-Like Macros

Use `constexpr` functions or templates instead of function-like macros:

```cpp
// Avoid - function-like macros
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define SQUARE(x) ((x) * (x))

// Preferred - constexpr functions or templates
template<typename T>
constexpr T max(T const& a, T const& b)
{
    return (a > b) ? a : b;
}

template<typename T>
constexpr T square(T const& x)
{
    return x * x;
}
```

**Rationale**: Function-like macros don't respect C++ scoping, don't perform type checking, and can have unexpected side effects due to multiple parameter evaluation. Templates and `constexpr` functions provide the same performance benefits with type safety.

### Never Use `std::endl`, Use `'\n'` Instead

Use the newline character instead of `std::endl` for line breaks:

```cpp
// Avoid - unnecessary flush
std::cout << "Hello" << std::endl;
std::cout << "Processing..." << std::endl;

// Preferred - just newline
std::cout << "Hello\n";
std::cout << "Processing...\n";
```

**Rationale**: `std::endl` forces a buffer flush which can significantly impact performance in loops or frequent output. Use `'\n'` for line breaks and explicitly call `std::flush` only when buffering control is actually needed.

### Never Use Magic Numbers

Define named constants instead of embedding literal values:

```cpp
// Avoid - magic numbers
if (retryCount > 3) { }
buffer.resize(1024);
timeout = 5000;
angle = value * 0.017453;

// Preferred - named constants
constexpr int MaxRetries = 3;
constexpr size_t DefaultBufferSize = 1024;
constexpr int DefaultTimeoutMs = 5000;
constexpr float DegToRad = 0.017453f;

if (retryCount > MaxRetries) { }
buffer.resize(DefaultBufferSize);
timeout = DefaultTimeoutMs;
angle = value * DegToRad;
```

**Rationale**: Magic numbers make code harder to understand and maintain. Named constants provide context, make code self-documenting, and centralize values that might need to change.

### Never Use Raw Function Pointers

Use `std::function` with type aliases instead of raw function pointers:

```cpp
// Avoid - raw function pointers
void processCallback(void (*callback)(int));
int (*operation)(int, int) = nullptr;

// Preferred - std::function with type alias
using ProcessCallback = std::function<void(int)>;
using BinaryOperation = std::function<int(int, int)>;

void processCallback(ProcessCallback callback);
BinaryOperation operation = nullptr;
```

**Rationale**: Raw function pointers have confusing syntax, limited functionality (can't capture), and don't work with lambdas or member functions. `std::function` provides a uniform interface for all callable objects.

### Never Use Implicit Boolean Checks for Pointers or `std::optional`

Do not rely on implicit truthiness of pointers or optionals in conditional expressions. Always use explicit comparisons or queries.

```cpp
// Avoid - implicit checks
if (ptr) { }
if (!ptr) { }
if (opt) { }
if (!opt) { }
if (uniquePtr) { }

// Preferred - explicit and unambiguous
MyClass* ptr = nullptr;
if (ptr != nullptr)
{
    // ...
}

if (ptr == nullptr)
{
    // ...
}

std::optional<int> opt;
if (opt.has_value())
{
    int value = *opt;
}

if (!opt.has_value())
{
    // ...
}

std::unique_ptr<MyClass> uniquePtr;
if (uniquePtr != nullptr)
{
    // ...
}

// For weak_ptr, lock then check the shared_ptr explicitly
std::weak_ptr<MyClass> weak;
auto locked = weak.lock();
if (locked != nullptr)
{
    // ...
}
```

**Rationale**: Explicit null and presence checks are clearer, prevent accidental misuse of implicit conversions, and align with our nullability and readability standards.

### Never Use `..` in Include Paths

Do not use parent-directory traversal (`..`) in include directives. Includes must be relative to the module root.

```cpp
// Avoid - parent directory traversal in includes
#include "../Core/ServiceLocator.hpp"
#include "../../UI/Views/FileView.hpp"

// Preferred - module-root relative includes
#include "Mosaic/Core/ServiceLocator.hpp"
#include "Mosaic/UI/Views/FileView.hpp"
```

**Rationale**: `..` in include paths is brittle and depends on file location, breaks consistency, and conflicts with our include order convention. Use module-root relative includes for clarity and stability.

## Resource Management (RAII)

### Prefer RAII Classes for Resource Management

Create scoped classes for automatic resource cleanup:

```cpp
class ScopedResource
{
private:
    ResourceType* resource = nullptr;

public:
    explicit ScopedResource(ResourceType* res) : resource(res) {}
    
    ~ScopedResource() 
    {
        if (resource) 
        {
            cleanupResource(resource);
        }
    }
    
    // Make non-copyable and non-movable for safety
    ScopedResource(ScopedResource const&) = delete;
    ScopedResource& operator=(ScopedResource const&) = delete;
    ScopedResource(ScopedResource&&) = delete;
    ScopedResource& operator=(ScopedResource&&) = delete;
};
```

### Use Smart Pointers for Ownership

- **`std::unique_ptr`** for single ownership
- **`std::shared_ptr`** only when shared ownership is needed
- Raw pointers only for non-owning references

```cpp
// Service ownership
std::unique_ptr<SystemService> systemService;
std::unique_ptr<SettingsService> settingsService;

// Resource management
std::unordered_map<std::string, std::unique_ptr<CachedImage>> imageCache;

// Non-owning reference
BaseView* getActiveView() const;  // Returns borrowed pointer
```

### Always Delete Copy/Move for RAII Classes

For RAII resource management classes, explicitly delete copy and move operations:

```cpp
class ResourceManager
{
public:
    explicit ResourceManager(Resource* res);
    ~ResourceManager();
    
    // Explicitly delete copy and move operations
    ResourceManager(ResourceManager const&) = delete;
    ResourceManager& operator=(ResourceManager const&) = delete;
    ResourceManager(ResourceManager&&) = delete;
    ResourceManager& operator=(ResourceManager&&) = delete;
};
```

**Rationale**: RAII classes manage unique resources and copying/moving them can lead to double-deletion or resource leaks. Explicit deletion makes the intent clear and prevents accidental misuse.

## Unused Variables and Parameters

### Prefer `[[maybe_unused]]` over `(void)variable`

Use the C++17 `[[maybe_unused]]` attribute to silence unused parameter or variable warnings. Do not use the C-style `(void)variable` expression.

```cpp
// Preferred - parameters
void render([[maybe_unused]] int debugFlags)
{
    // implementation
}

// Preferred - local variables
void update()
{
    [[maybe_unused]] bool inDebugMode = false;
    // implementation
}
```

```cpp
// Avoid - C-style suppression
void render(int debugFlags)
{
    (void)debugFlags; // Avoid
    // implementation
}
```

**Rationale**: `[[maybe_unused]]` is explicit, compile-time only, and self-documenting. It avoids superfluous runtime expressions and integrates with compiler diagnostics more cleanly.
