set(SOURCES
    Sources/Mosaic/CLI/Main.cpp
)

add_executable(
    MosaicCLI
)

target_sources(
    MosaicCLI
    PRIVATE
    ${SOURCES}
)

mosaic_setup_target(
    MosaicCLI
)

target_include_directories(
    MosaicCLI
    PRIVATE
    Sources
)

target_link_libraries(
    MosaicCLI
    PRIVATE
    MosaicCore
)

set_target_properties(
    MosaicCLI
    PROPERTIES
    OUTPUT_NAME "MosaicCLI"
    FOLDER "Mosaic/App"
)

mosaic_configure_build_info(MosaicCLI)
mosaic_configure_external_libraries(MosaicCLI)
mosaic_setup_target_extensions_auto(MosaicCLI)
