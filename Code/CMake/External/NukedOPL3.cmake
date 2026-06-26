# Nuked-OPL3 - Yamaha YMF262 (OPL3) emulator

mosaic_register_external_library("Nuked-OPL3" "Yamaha YMF262 (OPL3) emulator")

set(NUKED_OPL3_DIR "${CMAKE_BINARY_DIR}/external/nuked-opl3")
set(NUKED_OPL3_HEADER "${NUKED_OPL3_DIR}/opl3.h")
set(NUKED_OPL3_SOURCE "${NUKED_OPL3_DIR}/opl3.c")

# Download the header file
if(NOT EXISTS "${NUKED_OPL3_HEADER}")
    message(STATUS "Downloading Nuked-OPL3 header...")
    
    # Create the directory first
    file(MAKE_DIRECTORY "${NUKED_OPL3_DIR}")
    
    file(DOWNLOAD
        "https://raw.githubusercontent.com/nukeykt/Nuked-OPL3/master/opl3.h"
        "${NUKED_OPL3_HEADER}"
        STATUS DOWNLOAD_STATUS
        TIMEOUT 30
    )

    list(GET DOWNLOAD_STATUS 0 DOWNLOAD_RESULT)

    if(NOT DOWNLOAD_RESULT EQUAL 0)
        message(FATAL_ERROR "Failed to download Nuked-OPL3 header: ${DOWNLOAD_STATUS}")
    endif()

    message(STATUS "Nuked-OPL3 header downloaded successfully to ${NUKED_OPL3_HEADER}")
endif()

if(NOT EXISTS "${NUKED_OPL3_SOURCE}")
    message(STATUS "Downloading Nuked-OPL3 source...")
    
    file(DOWNLOAD
        "https://raw.githubusercontent.com/nukeykt/Nuked-OPL3/master/opl3.c"
        "${NUKED_OPL3_SOURCE}"
        STATUS DOWNLOAD_STATUS
        TIMEOUT 30
    )

    list(GET DOWNLOAD_STATUS 0 DOWNLOAD_RESULT)

    if(NOT DOWNLOAD_RESULT EQUAL 0)
        message(FATAL_ERROR "Failed to download Nuked-OPL3 source: ${DOWNLOAD_STATUS}")
    endif()

    message(STATUS "Nuked-OPL3 source downloaded successfully to ${NUKED_OPL3_SOURCE}")
endif()

add_library(
    nuked_opl3
    STATIC
    "${NUKED_OPL3_SOURCE}"
)

target_include_directories(
    nuked_opl3
    PUBLIC 
    "${NUKED_OPL3_DIR}"
)

set_target_properties(
    nuked_opl3
    PROPERTIES
        FOLDER
        "Externals/Nuked-OPL3"
)

suppress_external_warnings(nuked_opl3)
