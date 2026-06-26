add_executable(
    MosaicServerCLI
    Sources/Mosaic/ServerCLI/Main.cpp
)

mosaic_setup_target(MosaicServerCLI)

target_include_directories(
    MosaicServerCLI
    PRIVATE
    Sources
)

target_link_libraries(
    MosaicServerCLI
    PRIVATE
    MosaicServerCore
)

set_target_properties(
    MosaicServerCLI
    PROPERTIES
    OUTPUT_NAME "MosaicServerCLI"
    FOLDER "Mosaic/Server"
)

mosaic_configure_build_info(MosaicServerCLI)
mosaic_configure_external_libraries(MosaicServerCLI)


