function(mosaic_setup_target target_name)
    set(options "")
    set(oneValueArgs GROUP_NAME)
    set(multiValueArgs "")
    cmake_parse_arguments(ARG "${options}" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})

    if(ARG_GROUP_NAME)
        set(output_group ${ARG_GROUP_NAME})
    else()
        set(output_group ${target_name})
    endif()

    # Configure target properties
    set_target_properties(
        ${target_name}
        PROPERTIES
            # C++ standard settings
            CXX_STANDARD 23
            CXX_STANDARD_REQUIRED ON
            CXX_EXTENSIONS OFF
            # Output directory
            RUNTIME_OUTPUT_DIRECTORY "${MOSAIC_BINARIES_DIRECTORY}/${output_group}"
    )

    # Platform-specific compiler settings and definitions
    if(WIN32)
        target_compile_definitions(${target_name} PRIVATE MOSAIC_PLATFORM_WINDOWS)

    elseif(APPLE)
        target_compile_definitions(${target_name} PRIVATE MOSAIC_PLATFORM_MACOS)

    else()
        target_compile_definitions(${target_name} PRIVATE MOSAIC_PLATFORM_LINUX)
    endif()

    if(MSVC)
        target_compile_options(
            ${target_name}
            PRIVATE
            /W4 /utf-8 /MP
        )

    elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
        target_compile_options(
            ${target_name}
            PRIVATE
            -Wall
            -Wextra
            -Wpedantic
            -finput-charset=UTF-8
            -fexec-charset=UTF-8
            -Wno-missing-field-initializers
            -Wno-reorder-init-list
        )
    endif()
endfunction()

# Function to configure build information
function(mosaic_configure_build_info target_name)
    # Get build timestamp
    string(TIMESTAMP MOSAIC_BUILD_TIMESTAMP "%Y-%m-%d %H:%M:%S UTC" UTC)
    string(TIMESTAMP MOSAIC_BUILD_YEAR "%Y")
    
    # Get git information
    find_package(Git QUIET)
    set(MOSAIC_GIT_HASH "")
    set(MOSAIC_GIT_BRANCH "")
    set(MOSAIC_GIT_TAG "")
    set(MOSAIC_IS_GIT_DIRTY "false")
    
    if(Git_FOUND AND EXISTS "${CMAKE_SOURCE_DIR}/.git")
        # Get git hash
        execute_process(
            COMMAND ${GIT_EXECUTABLE} rev-parse --short HEAD
            WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
            OUTPUT_VARIABLE MOSAIC_GIT_HASH
            OUTPUT_STRIP_TRAILING_WHITESPACE
            ERROR_QUIET
        )
        
        # Get git branch
        execute_process(
            COMMAND ${GIT_EXECUTABLE} rev-parse --abbrev-ref HEAD
            WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
            OUTPUT_VARIABLE MOSAIC_GIT_BRANCH
            OUTPUT_STRIP_TRAILING_WHITESPACE
            ERROR_QUIET
        )
        
        # Get git tag (if on a tag)
        execute_process(
            COMMAND ${GIT_EXECUTABLE} describe --exact-match --tags HEAD
            WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
            OUTPUT_VARIABLE MOSAIC_GIT_TAG
            OUTPUT_STRIP_TRAILING_WHITESPACE
            ERROR_QUIET
        )
        
        # Check if working directory is dirty
        execute_process(
            COMMAND ${GIT_EXECUTABLE} diff --quiet HEAD
            WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
            RESULT_VARIABLE git_diff_result
            ERROR_QUIET
        )
        if(NOT git_diff_result EQUAL 0)
            set(MOSAIC_IS_GIT_DIRTY "true")
        endif()
    endif()
    
    # Determine version information using best practices:
    # 1. Git tags (primary source)
    # 2. VERSION file (fallback for development)
    # 3. Default version (last resort)
    set(MOSAIC_VERSION_STRING "0.1.0-dev")
    
    if(Git_FOUND AND EXISTS "${CMAKE_SOURCE_DIR}/.git")
        # Try to get version from git describe (most common practice)
        execute_process(
            COMMAND ${GIT_EXECUTABLE} describe --tags --abbrev=0
            WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
            OUTPUT_VARIABLE git_tag_version
            OUTPUT_STRIP_TRAILING_WHITESPACE
            ERROR_QUIET
        )
        
        if(git_tag_version)
            # Clean up the version (remove 'v' prefix if present)
            string(REGEX REPLACE "^v" "" MOSAIC_VERSION_STRING "${git_tag_version}")
            
            # Get additional info for development builds
            execute_process(
                COMMAND ${GIT_EXECUTABLE} describe --tags --long --dirty
                WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
                OUTPUT_VARIABLE git_describe_full
                OUTPUT_STRIP_TRAILING_WHITESPACE
                ERROR_QUIET
            )
            
            if(git_describe_full AND NOT git_describe_full STREQUAL git_tag_version)
                # We have commits since the last tag, use full describe
                string(REGEX REPLACE "^v" "" MOSAIC_VERSION_STRING "${git_describe_full}")
            endif()
        endif()
    endif()
    
    # If git didn't provide a version, try VERSION file
    if(MOSAIC_VERSION_STRING STREQUAL "0.1.0-unknown")
        set(version_file "${CMAKE_SOURCE_DIR}/VERSION")

        if(EXISTS "${version_file}")
            file(READ "${version_file}" file_version)
            string(STRIP "${file_version}" file_version)

            if(file_version)
                set(MOSAIC_VERSION_STRING "${file_version}")
            endif()
        endif()
    endif()
    
    # Configure the build info header
    set(build_info_dir "${CMAKE_CURRENT_BINARY_DIR}/Generated")
    file(MAKE_DIRECTORY "${build_info_dir}")
    
    configure_file(
        "${CMAKE_SOURCE_DIR}/Code/CMake/BuildInfo.hpp.in"
        "${build_info_dir}/${target_name}/BuildInfo.hpp"
        @ONLY
    )
    
    # Add the generated directories to include path  
    target_include_directories(
        ${target_name}
        PRIVATE 
        ${build_info_dir}
    )

    target_include_directories(
        ${target_name}
        PRIVATE
        "${CMAKE_BINARY_DIR}/Generated"
    )
    
    # Add a custom target that regenerates build info on every build to ensure git hash is always current
    add_custom_target(
        ${target_name}BuildInfo
        COMMAND
            ${CMAKE_COMMAND}
            -DMOSAIC_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
            -DOUTPUT_FILE="${build_info_dir}/Mosaic/BuildInfo.hpp"
            -P "${CMAKE_SOURCE_DIR}/Code/CMake/GenerateBuildInfo.cmake"
        COMMENT
            "Generating build information"
    )
    
    set_target_properties(
        ${target_name}BuildInfo
        PROPERTIES
            FOLDER "Mosaic"
    )

    set_target_properties(
        ${target_name}BuildInfo
        PROPERTIES
            FOLDER "Utilities"
    )

    add_dependencies(
        ${target_name}
        ${target_name}BuildInfo
    )
endfunction()

# Generate external libraries header now that all libraries are registered
function(mosaic_configure_external_libraries target_name)
    set(external_libraries_header_dir "${CMAKE_CURRENT_BINARY_DIR}/Generated/Mosaic")
    file(MAKE_DIRECTORY ${external_libraries_header_dir})
    mosaic_configure_external_libraries_internal("${external_libraries_header_dir}/ExternalLibraries.hpp")
endfunction()
