mosaic_register_external_library("Ark" "Modular C++23 foundation library")

set(ARK_OPTION_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(ARK_OPTION_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(ARK_OPTION_INSTALL OFF CACHE BOOL "" FORCE)
# Hosted Mosaic needs Ark STL bridges (string_view, iterator tags) while keeping generic backends.
set(ARK_OPTION_STL_COMPATIBILITY ON CACHE BOOL "" FORCE)

FetchContent_Declare(
    Ark
    GIT_REPOSITORY git@github.com:jdelezenne/Ark-Private.git
    GIT_TAG main
    FIND_PACKAGE_ARGS CONFIG
)

FetchContent_MakeAvailable(Ark)

foreach(_ark_target IN ITEMS
    Ark.Core
    Ark.Collections
    Ark.Compression
    Ark.Concurrency
    Ark.Cryptography
    Ark.Documents
    Ark.Imaging
    Ark.Logging
    Ark.Math
    Ark.Memory
    Ark.Strings
    Ark.Storage
    Ark.System
    Ark.Display
    Ark.Application
)
    if(TARGET ${_ark_target})
        set_target_properties(${_ark_target} PROPERTIES FOLDER "Externals/Ark")
        suppress_external_warnings(${_ark_target})
    endif()
endforeach()
