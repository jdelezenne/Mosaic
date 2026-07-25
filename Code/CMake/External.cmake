include(FetchContent)

include(ExternalLibraryRegistry)
include(MosaicFetch)

# Completely suppress all warnings and deprecations from external dependencies
set(CMAKE_MESSAGE_LOG_LEVEL ERROR)
set(CMAKE_SUPPRESS_DEVELOPER_WARNINGS ON)
set(CMAKE_SUPPRESS_REGENERATION ON)

# Disable warnings for all third-party dependencies
if(POLICY CMP0218)
    # CMake 4.2+: CMAKE_WARN_DEPRECATED / CMAKE_ERROR_DEPRECATED are ignored unless this policy is set.
    cmake_policy(SET CMP0218 OLD)
endif()
set(CMAKE_WARN_DEPRECATED OFF)
set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)

# Suppress CMake deprecation warnings from external dependencies
set(CMAKE_WARN_DEPRECATED OFF CACHE BOOL "" FORCE)
set(CMAKE_SUPPRESS_DEVELOPER_WARNINGS ON CACHE BOOL "" FORCE)

# Set policies to suppress deprecation warnings
if(POLICY CMP0048)
    cmake_policy(SET CMP0048 NEW)
endif()
if(POLICY CMP0077)
    cmake_policy(SET CMP0077 NEW)
endif()

# Helper function to suppress warnings for external targets
function(suppress_external_warnings TARGET_NAME)
    # Check if target exists
    if(NOT TARGET ${TARGET_NAME})
        return()
    endif()
    
    # Get target type
    get_target_property(TARGET_TYPE ${TARGET_NAME} TYPE)
    
    # Skip non-compilable targets (UTILITY, GLOBAL_TARGET, etc.)
    if(TARGET_TYPE STREQUAL "UTILITY" OR TARGET_TYPE STREQUAL "GLOBAL_TARGET")
        return()
    endif()
    
    # Handle INTERFACE targets differently
    if(TARGET_TYPE STREQUAL "INTERFACE_LIBRARY")
        # For INTERFACE targets, we can set INTERFACE compile options
        if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
            target_compile_options(${TARGET_NAME} INTERFACE -w)
        elseif(MSVC)
            target_compile_options(${TARGET_NAME} INTERFACE /w)
        endif()
    else()
        # For regular compilable targets, use PRIVATE
        if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
            target_compile_options(${TARGET_NAME} PRIVATE -w)
        elseif(MSVC)
            target_compile_options(${TARGET_NAME} PRIVATE /w)
        endif()
    endif()
endfunction()

# Ark first: foundation library and provider for zlib/bzip2 used by later deps.
include(External/Ark)
include(External/curl)
include(External/FreeType)
include(External/GLFW)
include(External/ImGui)
include(External/libdeflate)
include(External/NlohmannJson)
include(External/NukedOPL3)
include(External/STB)

set(CMAKE_SUPPRESS_DEVELOPER_WARNINGS OFF)
set(CMAKE_WARN_DEPRECATED OFF)

unset(CMAKE_MESSAGE_LOG_LEVEL)
