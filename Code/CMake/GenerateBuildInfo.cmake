# This script is run at build time to generate fresh build information

# Get build timestamp
string(TIMESTAMP MOSAIC_BUILD_TIMESTAMP "%Y-%m-%d %H:%M:%S UTC" UTC)
string(TIMESTAMP MOSAIC_BUILD_YEAR "%Y")

# Get git information
find_program(GIT_EXECUTABLE git)
set(MOSAIC_GIT_HASH "")
set(MOSAIC_GIT_BRANCH "")
set(MOSAIC_GIT_TAG "")
set(MOSAIC_IS_GIT_DIRTY "false")

if(GIT_EXECUTABLE AND EXISTS "${MOSAIC_SOURCE_DIR}/.git")
    # Get git hash
    execute_process(
        COMMAND ${GIT_EXECUTABLE} rev-parse --short HEAD
        WORKING_DIRECTORY ${MOSAIC_SOURCE_DIR}
        OUTPUT_VARIABLE MOSAIC_GIT_HASH
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET
    )
    
    # Get git branch
    execute_process(
        COMMAND ${GIT_EXECUTABLE} rev-parse --abbrev-ref HEAD
        WORKING_DIRECTORY ${MOSAIC_SOURCE_DIR}
        OUTPUT_VARIABLE MOSAIC_GIT_BRANCH
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET
    )
    
    # Get git tag (if on a tag)
    execute_process(
        COMMAND ${GIT_EXECUTABLE} describe --exact-match --tags HEAD
        WORKING_DIRECTORY ${MOSAIC_SOURCE_DIR}
        OUTPUT_VARIABLE MOSAIC_GIT_TAG
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET
    )
    
    # Check if working directory is dirty
    execute_process(
        COMMAND ${GIT_EXECUTABLE} diff --quiet HEAD
        WORKING_DIRECTORY ${MOSAIC_SOURCE_DIR}
        RESULT_VARIABLE GIT_DIFF_RESULT
        ERROR_QUIET
    )
    if(NOT GIT_DIFF_RESULT EQUAL 0)
        set(MOSAIC_IS_GIT_DIRTY "true")
    endif()
endif()

# Determine version information using best practices:
# 1. Git tags (primary source)
# 2. VERSION file (fallback for development)  
# 3. Default version (last resort)
set(MOSAIC_VERSION_STRING "0.1.0-unknown")

if(GIT_EXECUTABLE AND EXISTS "${MOSAIC_SOURCE_DIR}/.git")
    # Try to get version from git describe (most common practice)
    execute_process(
        COMMAND ${GIT_EXECUTABLE} describe --tags --abbrev=0
        WORKING_DIRECTORY ${MOSAIC_SOURCE_DIR}
        OUTPUT_VARIABLE GIT_TAG_VERSION
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET
    )
    
    if(GIT_TAG_VERSION)
        # Clean up the version (remove 'v' prefix if present)
        string(REGEX REPLACE "^v" "" MOSAIC_VERSION_STRING "${GIT_TAG_VERSION}")
        
        # Get additional info for development builds
        execute_process(
            COMMAND ${GIT_EXECUTABLE} describe --tags --long --dirty
            WORKING_DIRECTORY ${MOSAIC_SOURCE_DIR}
            OUTPUT_VARIABLE GIT_DESCRIBE_FULL
            OUTPUT_STRIP_TRAILING_WHITESPACE
            ERROR_QUIET
        )
        
        if(GIT_DESCRIBE_FULL AND NOT GIT_DESCRIBE_FULL STREQUAL GIT_TAG_VERSION)
            # We have commits since the last tag, use full describe
            string(REGEX REPLACE "^v" "" MOSAIC_VERSION_STRING "${GIT_DESCRIBE_FULL}")
        endif()
    endif()
endif()

# If git didn't provide a version, try VERSION file
if(MOSAIC_VERSION_STRING STREQUAL "0.1.0-unknown")
    set(VERSION_FILE "${MOSAIC_SOURCE_DIR}/VERSION")
    if(EXISTS "${VERSION_FILE}")
        file(READ "${VERSION_FILE}" FILE_VERSION)
        string(STRIP "${FILE_VERSION}" FILE_VERSION)
        if(FILE_VERSION)
            set(MOSAIC_VERSION_STRING "${FILE_VERSION}")
        endif()
    endif()
endif()

# Configure the build info header
configure_file(
    "${MOSAIC_SOURCE_DIR}/Code/CMake/BuildInfo.hpp.in"
    "${OUTPUT_FILE}"
    @ONLY
)
