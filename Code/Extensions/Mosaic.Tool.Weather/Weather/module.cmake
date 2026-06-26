# Weather module CMake configuration
# Handles platform-specific HTTP library dependencies

if(WIN32)
    # Use WinHTTP on Windows
    target_link_libraries(${MOSAIC_CURRENT_MODULE_TARGET} PRIVATE
        winhttp
    )
endif()

# Add any weather-specific compiler definitions
target_compile_definitions(${MOSAIC_CURRENT_MODULE_TARGET} PRIVATE
    WEATHER_EXTENSION_VERSION="1.0.0"
)
