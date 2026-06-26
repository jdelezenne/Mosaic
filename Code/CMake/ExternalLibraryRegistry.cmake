# External Library Registry
# This file provides functions to register external libraries for automatic inclusion in the About dialog

# Global property to store external library information
define_property(GLOBAL PROPERTY MOSAIC_EXTERNAL_LIBRARIES
    BRIEF_DOCS "List of external libraries used by Mosaic"
    FULL_DOCS "List of external libraries used by Mosaic, stored as semicolon-separated entries in the format NAME;DESCRIPTION"
)

# Function to register an external library
# Usage: mosaic_register_external_library("Library Name" "Library description")
function(mosaic_register_external_library NAME DESCRIPTION)
    # Validate inputs
    if(NOT NAME OR NOT DESCRIPTION)
        message(WARNING "mosaic_register_external_library: Both NAME and DESCRIPTION must be provided")
        return()
    endif()
    
    # Escape any problematic characters in the strings
    string(REPLACE "\"" "\\\"" NAME_ESCAPED "${NAME}")
    string(REPLACE "\"" "\\\"" DESCRIPTION_ESCAPED "${DESCRIPTION}")
    
    # Get current list of libraries
    get_property(CURRENT_LIBRARIES GLOBAL PROPERTY MOSAIC_EXTERNAL_LIBRARIES)
    
    # Check for duplicates by looking for the name in existing entries
    if(CURRENT_LIBRARIES)
        list(LENGTH CURRENT_LIBRARIES LIST_LENGTH)
        set(INDEX 0)
        while(INDEX LESS LIST_LENGTH)
            list(GET CURRENT_LIBRARIES ${INDEX} EXISTING_NAME)
            if(EXISTING_NAME STREQUAL NAME_ESCAPED)
                message(VERBOSE "External library '${NAME}' already registered, skipping duplicate")
                return()
            endif()
            math(EXPR INDEX "${INDEX} + 2")
        endwhile()
    endif()
    
    # Create library entry
    set(LIBRARY_ENTRY "${NAME_ESCAPED};${DESCRIPTION_ESCAPED}")
    
    # Add new library to list
    list(APPEND CURRENT_LIBRARIES "${LIBRARY_ENTRY}")
    
    # Update global property
    set_property(GLOBAL PROPERTY MOSAIC_EXTERNAL_LIBRARIES "${CURRENT_LIBRARIES}")
    
    message(VERBOSE "Registered external library: ${NAME}")
endfunction()

# Function to get all registered external libraries
# This is used by the generation script
function(mosaic_get_external_libraries OUTPUT_VAR)
    get_property(LIBRARIES GLOBAL PROPERTY MOSAIC_EXTERNAL_LIBRARIES)
    set(${OUTPUT_VAR} "${LIBRARIES}" PARENT_SCOPE)
endfunction()

# Internal function to configure external libraries header file
function(mosaic_configure_external_libraries_internal OUTPUT_FILE)
    # Set up variables for template substitution
    get_property(EXTERNAL_LIBRARIES GLOBAL PROPERTY MOSAIC_EXTERNAL_LIBRARIES)
    
    # Convert the library list to C++ array initialization format
    set(EXTERNAL_LIBRARIES_CPP "")
    
    if(EXTERNAL_LIBRARIES)
        # Process pairs of entries (name, description, name, description, ...)
        list(LENGTH EXTERNAL_LIBRARIES LIST_LENGTH)
        math(EXPR PAIRS_COUNT "${LIST_LENGTH} / 2")
        
        set(INDEX 0)
        while(INDEX LESS LIST_LENGTH)
            list(GET EXTERNAL_LIBRARIES ${INDEX} LIB_NAME)
            math(EXPR DESC_INDEX "${INDEX} + 1")
            if(DESC_INDEX LESS LIST_LENGTH)
                list(GET EXTERNAL_LIBRARIES ${DESC_INDEX} LIB_DESCRIPTION)
                
                # Add to C++ array format
                if(NOT EXTERNAL_LIBRARIES_CPP STREQUAL "")
                    string(APPEND EXTERNAL_LIBRARIES_CPP ",\n        ")
                endif()
                string(APPEND EXTERNAL_LIBRARIES_CPP "{\"${LIB_NAME}\", \"${LIB_DESCRIPTION}\"}")
            endif()
            math(EXPR INDEX "${INDEX} + 2")
        endwhile()
        
        string(APPEND EXTERNAL_LIBRARIES_CPP ",")
        set(EXTERNAL_LIBRARIES_COUNT ${PAIRS_COUNT})
    endif()
    
    # If no libraries were found, create empty array
    if(EXTERNAL_LIBRARIES_CPP STREQUAL "")
        set(EXTERNAL_LIBRARIES_CPP "")
        set(EXTERNAL_LIBRARIES_COUNT 0)
    endif()
    
    # Configure the external libraries header
    configure_file(
        "${CMAKE_SOURCE_DIR}/Code/CMake/ExternalLibraries.hpp.in"
        "${OUTPUT_FILE}"
        @ONLY
    )
    
    message(STATUS "Generated external libraries header with ${EXTERNAL_LIBRARIES_COUNT} libraries")
endfunction()

# Function to configure external libraries information
function(mosaic_configure_external_libraries TARGET_NAME)
    # Set up variables for template substitution
    get_property(EXTERNAL_LIBRARIES GLOBAL PROPERTY MOSAIC_EXTERNAL_LIBRARIES)
    
    # Convert the library list to C++ array initialization format
    set(EXTERNAL_LIBRARIES_CPP "")
    
    if(EXTERNAL_LIBRARIES)
        foreach(LIBRARY_ENTRY ${EXTERNAL_LIBRARIES})
            # Split the entry into name and description
            string(REPLACE ";" "~SEMICOLON~" LIBRARY_ENTRY_ESCAPED "${LIBRARY_ENTRY}")
            string(REGEX MATCH "^([^~]+)~SEMICOLON~(.+)$" MATCH_RESULT "${LIBRARY_ENTRY_ESCAPED}")
            if(MATCH_RESULT)
                set(LIB_NAME "${CMAKE_MATCH_1}")
                set(LIB_DESCRIPTION "${CMAKE_MATCH_2}")
                
                # Add to C++ array format
                if(NOT EXTERNAL_LIBRARIES_CPP STREQUAL "")
                    string(APPEND EXTERNAL_LIBRARIES_CPP ",\n        ")
                endif()
                string(APPEND EXTERNAL_LIBRARIES_CPP "{\"${LIB_NAME}\", \"${LIB_DESCRIPTION}\"}")
            endif()
        endforeach()
    endif()
    
    # If no libraries were found, add a placeholder
    if(EXTERNAL_LIBRARIES_CPP STREQUAL "")
        set(EXTERNAL_LIBRARIES_CPP "{\"No external libraries\", \"\"}")
    endif()
    
    # Calculate array size
    if(EXTERNAL_LIBRARIES)
        list(LENGTH EXTERNAL_LIBRARIES EXTERNAL_LIBRARIES_COUNT)
    else()
        set(EXTERNAL_LIBRARIES_COUNT 1)
    endif()
    
    # Configure the external libraries header
    set(OUTPUT_FILE "${CMAKE_BINARY_DIR}/Generated/Mosaic/ExternalLibraries.hpp")
    configure_file(
        "${CMAKE_SOURCE_DIR}/Code/CMake/ExternalLibraries.hpp.in"
        "${OUTPUT_FILE}"
        @ONLY
    )
    
    # Make sure the target includes the generated directory
    target_include_directories(${TARGET_NAME} PRIVATE "${CMAKE_BINARY_DIR}/Generated")
    
    message(STATUS "Configured external libraries for ${TARGET_NAME} (${EXTERNAL_LIBRARIES_COUNT} libraries)")
endfunction()
