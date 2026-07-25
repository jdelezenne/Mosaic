list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/CMake")

include("CMake/External.cmake")
include("CMake/Extensions.cmake")
include("CMake/Mosaic.cmake")

add_subdirectory(MosaicCore)
add_subdirectory(MosaicUI)
add_subdirectory(MosaicWorkspace)

# Discover extensions before app targets so selective extensions.json can resolve
set(extensions_root "${CMAKE_CURRENT_SOURCE_DIR}/Extensions")
message(STATUS "[Extensions] Building all available extensions to central location")
mosaic_discover_extensions("${extensions_root}" MOSAIC_DISCOVERED_MODULES MOSAIC_EXTENSION_MANIFESTS)

if(MOSAIC_EXTENSION_MANIFESTS)
    foreach(extension_manifest IN LISTS MOSAIC_EXTENSION_MANIFESTS)
        get_filename_component(extension_dir "${extension_manifest}" DIRECTORY)
        get_filename_component(extension_name "${extension_dir}" NAME)
        message(STATUS "[Extensions] Extension: ${extension_name} manifest=${extension_manifest}")
    endforeach()
else()
    message(STATUS "[Extensions] No extensions discovered under ${CMAKE_CURRENT_SOURCE_DIR}/Extensions")
endif()

if(MOSAIC_DISCOVERED_MODULES)
    message(STATUS "[Extensions] Module targets: ${MOSAIC_DISCOVERED_MODULES}")
endif()

set(MOSAIC_DISCOVERED_MODULES "${MOSAIC_DISCOVERED_MODULES}" CACHE INTERNAL "Discovered extension modules")
set(MOSAIC_EXTENSION_MANIFESTS "${MOSAIC_EXTENSION_MANIFESTS}" CACHE INTERNAL "Discovered extension manifests")
set(MOSAIC_EXTENSIONS_ROOT "${extensions_root}" CACHE INTERNAL "Extensions root directory")

message(STATUS "[Extensions] Extensions root set to: ${MOSAIC_EXTENSIONS_ROOT}")

add_subdirectory(MosaicShell)
add_subdirectory(MosaicAtlas)

#add_subdirectory(MosaicDesktop)
add_subdirectory(MosaicCLI)

add_subdirectory(MosaicServerCore)
add_subdirectory(MosaicServer)
add_subdirectory(MosaicServerCLI)
