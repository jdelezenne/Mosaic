# Extension and module manifest filename constants
set(MOSAIC_EXTENSION_MANIFEST_FILENAME "extension.json")
set(MOSAIC_MODULE_MANIFEST_FILENAME "module.json")

function(mosaic_parse_json_array OUT_VAR JSON PATH)
    # Returns a CMake list from a JSON array at PATH
    string(
        JSON length
        ERROR_VARIABLE length_error
        LENGTH "${JSON}" ${PATH}
    )

    if(length_error OR NOT length)
        set(${OUT_VAR} "" PARENT_SCOPE)
        return()
    endif()

    set(list)
    math(EXPR last "${length} - 1")

    foreach(i RANGE 0 ${last})
        string(
            JSON value
            ERROR_VARIABLE value_error
            GET "${JSON}" ${PATH} ${i}
        )

        if(value_error)
            message(WARNING "[Extensions] Failed to read array element ${i} from ${PATH}")
            continue()
        endif()

        list(APPEND list "${value}")
    endforeach()

    set(${OUT_VAR} "${list}" PARENT_SCOPE)
endfunction()

function(mosaic_get_copy_dir_if_newer_script OUT_PATH)
    set(script_path "${CMAKE_CURRENT_BINARY_DIR}/mosaic_copy_dir_if_newer.cmake")
    file(WRITE "${script_path}" "if(NOT DEFINED src)\n  message(FATAL_ERROR \"src not defined\")\nendif()\nif(NOT DEFINED dst)\n  message(FATAL_ERROR \"dst not defined\")\nendif()\nif(NOT EXISTS \"\${src}\")\n  return()\nendif()\n# If destination does not exist, copy\nif(NOT EXISTS \"\${dst}\")\n  execute_process(COMMAND \"${CMAKE_COMMAND}\" -E copy_directory \"\${src}\" \"\${dst}\" RESULT_VARIABLE rv)\n  if(NOT rv EQUAL 0)\n    message(FATAL_ERROR \"Copy failed\")\n  endif()\n  return()\nendif()\n# Compare directory mtimes only (non-recursive)\nfile(TIMESTAMP \"\${src}\" src_epoch \"%s\" UTC)\nfile(TIMESTAMP \"\${dst}\" dst_epoch \"%s\" UTC)\nif(src_epoch GREATER dst_epoch)\n  execute_process(COMMAND \"${CMAKE_COMMAND}\" -E copy_directory \"\${src}\" \"\${dst}\" RESULT_VARIABLE rv)\n  if(NOT rv EQUAL 0)\n    message(FATAL_ERROR \"Copy failed\")\n  endif()\nendif()\n")
    set(${OUT_PATH} "${script_path}" PARENT_SCOPE)
endfunction()

function(mosaic_add_module_from_manifest MODULE_MANIFEST EXTENSION_NAME OUT_TARGET)
    # Track module manifest files for changes
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${MODULE_MANIFEST}")
    
    # Check if manifest file exists and can be read
    if(NOT EXISTS "${MODULE_MANIFEST}")
        message(FATAL_ERROR "[Extensions] Module manifest not found: ${MODULE_MANIFEST}")
        return()
    endif()
    
    file(READ "${MODULE_MANIFEST}" module_json)

    if(NOT module_json)
        message(FATAL_ERROR "[Extensions] Failed to read module manifest: ${MODULE_MANIFEST}")
        return()
    endif()
    
    get_filename_component(module_dir "${MODULE_MANIFEST}" DIRECTORY)

    # Name
    string(JSON name ERROR_VARIABLE name_error GET "${module_json}" name)

    if(name_error)
        get_filename_component(base "${MODULE_MANIFEST}" NAME_WE)
        set(name "${base}")
    endif()

    # Type (optional: default to SHARED)
    string(JSON type ERROR_VARIABLE type_error GET "${module_json}" type)

    if(type_error OR type STREQUAL "")
        set(type SHARED)
    endif()

    # Validate JSON format first
    string(JSON json_validation ERROR_VARIABLE json_validation_error TYPE "${module_json}")

    if(json_validation_error)
        message(FATAL_ERROR "[Extensions] Invalid JSON format in manifest: ${MODULE_MANIFEST}")
        return()
    endif()

    # Platforms (optional)
    string(JSON platforms_length ERROR_VARIABLE platforms_length_error LENGTH "${module_json}" platforms)

    if(NOT platforms_length_error)
        mosaic_parse_json_array(platforms "${module_json}" platforms)
        set(current_platform "")

        if(APPLE)
            set(current_platform "macOS")
        elseif(WIN32)
            set(current_platform "Windows")
        elseif(UNIX)
            set(current_platform "Linux")
        endif()

        if(platforms AND NOT current_platform STREQUAL "")
            list(FIND platforms "${current_platform}" platform_index)

            if(platform_index EQUAL -1)
                message(STATUS "[Extensions] Skipping module ${name} (platform ${current_platform} not in declared platforms: ${platforms})")
                set(${OUT_TARGET} "" PARENT_SCOPE)
                return()
            endif()
        endif()
    endif()

    # Sources (optional, falls back to glob)
    string(JSON sources_length ERROR_VARIABLE sources_length_error LENGTH "${module_json}" sources)

    if(NOT sources_length_error)
        mosaic_parse_json_array(sources "${module_json}" sources)
    else()
        set(sources)
    endif()

    if(NOT sources)
        file(GLOB_RECURSE sources CONFIGURE_DEPENDS
            "${module_dir}/Sources/*.cpp"
            "${module_dir}/Sources/*.hpp")
        if(NOT sources)
            message(FATAL_ERROR "[Extensions] No source files found for module ${name} in ${module_dir}/Sources/")
            return()
        endif()
    else()
        set(absolute_sources)

        foreach(source IN LISTS sources)
            list(APPEND absolute_sources "${module_dir}/${source}")
        endforeach()

        set(sources ${absolute_sources})
    endif()

    # Include directories (optional)
    string(JSON includes_length ERROR_VARIABLE includes_length_error LENGTH "${module_json}" includes)

    if(NOT includes_length_error)
        mosaic_parse_json_array(includes "${module_json}" includes)
        set(absolute_includes)
        foreach(include IN LISTS includes)
            list(APPEND absolute_includes "${module_dir}/${include}")
        endforeach()
    else()
        set(absolute_includes)
    endif()

    # Definitions (optional)
    string(JSON definitions_length ERROR_VARIABLE definitions_length_error LENGTH "${module_json}" definitions)

    if(NOT definitions_length_error)
        mosaic_parse_json_array(definitions "${module_json}" definitions)
    endif()

    # Module dependencies (optional)
    string(JSON dependencies_length ERROR_VARIABLE dependencies_length_error LENGTH "${module_json}" dependencies)

    if(NOT dependencies_length_error)
        mosaic_parse_json_array(raw_dependencies "${module_json}" dependencies)
        set(dependencies)
        foreach(dependency IN LISTS raw_dependencies)
            list(APPEND dependencies "${dependency}")
        endforeach()
    else()
        set(dependencies)
    endif()

    # Libraries (optional)
    string(JSON libraries_length ERROR_VARIABLE libraries_length_error LENGTH "${module_json}" libraries)

    if(NOT libraries_length_error)
        mosaic_parse_json_array(libraries "${module_json}" libraries)
    else()
        set(libraries)
    endif()

    # Use fully qualified name for target (keep full extension name)
    # For root-level modules, use just the extension name; for subdirectory modules, use extension.module
    get_filename_component(module_dir_name "${module_dir}" NAME)
    if("${module_dir_name}" STREQUAL "${EXTENSION_NAME}")
        # Root-level module: use just the extension name
        set(target_name "${EXTENSION_NAME}")
    else()
        # Subdirectory module: use extension.module format
        set(target_name "${EXTENSION_NAME}.${name}")
    endif()

    add_library(
        ${target_name}
        ${type}
        ${sources}
    )

    # Place built artifacts in shared Extensions directory
    set(extension_binary_dir "${MOSAIC_BINARIES_DIRECTORY}/Extensions/${EXTENSION_NAME}")

    mosaic_setup_target(
        ${target_name}
        GROUP_NAME "Extensions"
    )
    
    # Override output directory to place extensions in their specific subdirectories
    set_target_properties(
        ${target_name}
        PROPERTIES
        LIBRARY_OUTPUT_DIRECTORY "${extension_binary_dir}"
        RUNTIME_OUTPUT_DIRECTORY "${extension_binary_dir}"
        ARCHIVE_OUTPUT_DIRECTORY "${extension_binary_dir}"
    )

    target_include_directories(
        ${target_name}
        PUBLIC
            "${CMAKE_SOURCE_DIR}/Sources"
            ${absolute_includes}
    )

    target_link_libraries(
        ${target_name}
        PUBLIC
            MosaicCore
            ${dependencies}
            ${libraries}
    )

    # Let all symbols be exported by default (like Unreal Engine)
    # Only ensure CreateModule is visible for dynamic loading
    if(UNIX AND NOT APPLE)
        target_link_options(${target_name} PRIVATE "-Wl,--export-dynamic")
    endif()

    # Add standard extension defines
    target_compile_definitions(
        ${target_name}
        PRIVATE
        MOSAIC_EXTENSION_NAME="${EXTENSION_NAME}"
        MOSAIC_MODULE_NAME="${target_name}"
    )

    if(definitions)
        target_compile_definitions(
            ${target_name}
            PUBLIC
            ${definitions}
        )
    endif()

    # Allow module-specific extra CMake instructions
    set(module_extra "${module_dir}/module.cmake")

    if(EXISTS "${module_extra}")
        # Track module.cmake files for changes
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${module_extra}")

        # Expose helper variables to the included script
        set(MOSAIC_CURRENT_MODULE_TARGET ${target_name})
        set(MOSAIC_CURRENT_MODULE_DIR ${module_dir})
        include("${module_extra}")
    endif()
    # Set output name to match target name convention
    if("${module_dir_name}" STREQUAL "${EXTENSION_NAME}")
        # Root-level module: use just the extension name
        set(output_name "${EXTENSION_NAME}")
    else()
        # Subdirectory module: use extension.module format
        set(output_name "${EXTENSION_NAME}.${name}")
    endif()
    
    set_target_properties(
        ${target_name}
        PROPERTIES
        OUTPUT_NAME "${output_name}"
    )

    set_target_properties(
        ${target_name}
        PROPERTIES
        FOLDER "Extensions"
    )

    # Ensure extension manifest is copied to the output folder
    # Handle both root-level modules and subdirectory modules
    get_filename_component(potential_extension_dir "${module_dir}" DIRECTORY)
    set(potential_extension_manifest "${potential_extension_dir}/${MOSAIC_EXTENSION_MANIFEST_FILENAME}")
    
    # Check if extension manifest exists in parent directory (subdirectory module case)
    if(EXISTS "${potential_extension_manifest}")
        set(extension_source_dir "${potential_extension_dir}")
        set(extension_manifest "${potential_extension_manifest}")
    else()
        # Root-level module: extension manifest is in the same directory as module manifest
        set(extension_source_dir "${module_dir}")
        set(extension_manifest "${module_dir}/${MOSAIC_EXTENSION_MANIFEST_FILENAME}")
    endif()

    if(EXISTS "${extension_manifest}")
        add_custom_command(
            TARGET ${target_name} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E make_directory "${extension_binary_dir}"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "${extension_manifest}" "${extension_binary_dir}/"
            VERBATIM
        )

        # Copy custom icon declared in manifest: { "icon": "<filename>" }
        file(READ "${extension_manifest}" extension_json)
        string(JSON icon ERROR_VARIABLE icon_error GET "${extension_json}" icon)

        if(NOT icon_error AND NOT icon STREQUAL "")
            set(extension_icon_custom "${extension_source_dir}/${icon}")
            if(EXISTS "${extension_icon_custom}")
                add_custom_command(
                    TARGET ${target_name} POST_BUILD
                    COMMAND ${CMAKE_COMMAND} -E make_directory "${extension_binary_dir}"
                    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${extension_icon_custom}" "${extension_binary_dir}/"
                    VERBATIM
                )
            endif()
        endif()

        # Copy additional resources declared in manifest: { "resources": ["folder/", "file.ext", "Images/*", ...] }
        string(JSON resources_length ERROR_VARIABLE resources_length_error LENGTH "${extension_json}" resources)
        
        if(NOT resources_length_error AND resources_length GREATER 0)
            # Iterate through each resource entry
            math(EXPR max_index "${resources_length} - 1")
            foreach(resource_index RANGE 0 ${max_index})
                string(JSON resource_path ERROR_VARIABLE resource_error GET "${extension_json}" resources ${resource_index})
                
                if(NOT resource_error AND NOT resource_path STREQUAL "")
                    # Check if resource path contains glob patterns (* or ?)
                    string(FIND "${resource_path}" "*" glob_star_pos)
                    string(FIND "${resource_path}" "?" glob_question_pos)
                    
                    if(glob_star_pos GREATER -1 OR glob_question_pos GREATER -1)
                        # Handle glob pattern
                        set(glob_pattern "${extension_source_dir}/${resource_path}")
                        file(GLOB matched_resources CONFIGURE_DEPENDS "${glob_pattern}")
                        
                        if(matched_resources)
                            foreach(matched_resource IN LISTS matched_resources)
                                # Calculate relative path from extension source directory
                                file(RELATIVE_PATH relative_resource "${extension_source_dir}" "${matched_resource}")
                                set(dest_resource "${extension_binary_dir}/${relative_resource}")
                                
                                if(IS_DIRECTORY "${matched_resource}")
                                    add_custom_command(
                                        TARGET ${target_name} POST_BUILD
                                        COMMAND ${CMAKE_COMMAND} -E copy_directory "${matched_resource}" "${dest_resource}"
                                        COMMENT "Copying extension resource directory (glob): ${relative_resource}"
                                        VERBATIM
                                    )
                                else()
                                    # Ensure destination directory exists for the file
                                    get_filename_component(dest_dir "${dest_resource}" DIRECTORY)
                                    add_custom_command(
                                        TARGET ${target_name} POST_BUILD
                                        COMMAND ${CMAKE_COMMAND} -E make_directory "${dest_dir}"
                                        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${matched_resource}" "${dest_resource}"
                                        COMMENT "Copying extension resource file (glob): ${relative_resource}"
                                        VERBATIM
                                    )
                                endif()
                            endforeach()
                        else()
                            message(WARNING "[Extensions] No resources matched glob pattern for extension ${EXTENSION_NAME}: ${resource_path}")
                        endif()
                    else()
                        # Handle exact path (directory or file)
                        set(source_resource "${extension_source_dir}/${resource_path}")
                        set(dest_resource "${extension_binary_dir}/${resource_path}")
                        
                        if(EXISTS "${source_resource}")
                            # Check if it's a directory or file
                            if(IS_DIRECTORY "${source_resource}")
                                add_custom_command(
                                    TARGET ${target_name} POST_BUILD
                                    COMMAND ${CMAKE_COMMAND} -E copy_directory "${source_resource}" "${dest_resource}"
                                    COMMENT "Copying extension resource directory: ${resource_path}"
                                    VERBATIM
                                )
                            else()
                                # Ensure destination directory exists for the file
                                get_filename_component(dest_dir "${dest_resource}" DIRECTORY)
                                add_custom_command(
                                    TARGET ${target_name} POST_BUILD
                                    COMMAND ${CMAKE_COMMAND} -E make_directory "${dest_dir}"
                                    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${source_resource}" "${dest_resource}"
                                    COMMENT "Copying extension resource file: ${resource_path}"
                                    VERBATIM
                                )
                            endif()
                        else()
                            message(WARNING "[Extensions] Resource not found for extension ${EXTENSION_NAME}: ${resource_path}")
                        endif()
                    endif()
                endif()
            endforeach()
        endif()
    endif()

    # Ensure the extension directory exists (library is already built directly here)
    add_custom_command(
        TARGET ${target_name} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "${extension_binary_dir}"
        VERBATIM
    )

    # Touch a stamp file to refresh the directory mtime for copy checks
    add_custom_command(
        TARGET ${target_name} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E remove -f "${extension_binary_dir}/.mosaic_ext_stamp"
        COMMAND ${CMAKE_COMMAND} -E touch "${extension_binary_dir}/.mosaic_ext_stamp"
        VERBATIM
    )

    set(${OUT_TARGET} ${target_name} PARENT_SCOPE)
endfunction()

function(mosaic_discover_extensions_from_json_config JSON_CONFIG_FILE EXTENSIONS_ROOT OUT_MODULE_TARGETS OUT_MANIFESTS)
    if(NOT EXISTS "${JSON_CONFIG_FILE}")
        message(WARNING "[Extensions] Extension configuration file not found: ${JSON_CONFIG_FILE}")
        set(${OUT_MODULE_TARGETS} "" PARENT_SCOPE)
        set(${OUT_MANIFESTS} "" PARENT_SCOPE)
        return()
    endif()

    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${JSON_CONFIG_FILE}")
    
    file(READ "${JSON_CONFIG_FILE}" config_json)
    if(NOT config_json)
        message(WARNING "[Extensions] Failed to read extension configuration file: ${JSON_CONFIG_FILE}")
        set(${OUT_MODULE_TARGETS} "" PARENT_SCOPE)
        set(${OUT_MANIFESTS} "" PARENT_SCOPE)
        return()
    endif()

    # Validate JSON format
    string(JSON config_json_validation ERROR_VARIABLE config_json_validation_error TYPE "${config_json}")
    if(config_json_validation_error)
        message(WARNING "[Extensions] Invalid JSON format in extension configuration file: ${JSON_CONFIG_FILE}")
        set(${OUT_MODULE_TARGETS} "" PARENT_SCOPE)
        set(${OUT_MANIFESTS} "" PARENT_SCOPE)
        return()
    endif()

    # Get extensions array
    string(JSON extensions_length ERROR_VARIABLE extensions_length_error LENGTH "${config_json}" extensions)
    if(extensions_length_error)
        message(WARNING "[Extensions] No 'extensions' array found in configuration file: ${JSON_CONFIG_FILE}")
        set(${OUT_MODULE_TARGETS} "" PARENT_SCOPE)
        set(${OUT_MANIFESTS} "" PARENT_SCOPE)
        return()
    endif()

    mosaic_parse_json_array(extension_names "${config_json}" extensions)
    
    set(targets)
    set(extension_outputs)
    
    foreach(extension_name IN LISTS extension_names)
        set(extension_dir "${EXTENSIONS_ROOT}/${extension_name}")
        set(manifest "${extension_dir}/${MOSAIC_EXTENSION_MANIFEST_FILENAME}")
        
        if(NOT EXISTS "${manifest}")
            message(WARNING "[Extensions] Extension manifest not found: ${manifest}")
            continue()
        endif()
        
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${manifest}")
        
        file(READ "${manifest}" json)
        if(NOT json)
            message(WARNING "[Extensions] Failed to read extension manifest: ${manifest}")
            continue()
        endif()

        # Validate extension JSON
        string(JSON extension_json_validation ERROR_VARIABLE extension_json_validation_error TYPE "${json}")
        if(extension_json_validation_error)
            message(WARNING "[Extensions] Invalid JSON format in extension manifest: ${manifest}")
            continue()
        endif()

        # Modules list
        string(JSON modules_length ERROR_VARIABLE modules_length_error LENGTH "${json}" modules)
        if(modules_length_error)
            message(WARNING "[Extensions] No 'modules' array found in extension manifest: ${manifest}")
            continue()
        endif()
        
        mosaic_parse_json_array(modules "${json}" modules)
        
        foreach(module IN LISTS modules)
            # Resolve module manifest path (allow either <dir>/<name>.module or <dir>/<name>/<name>.module)
            set(module_manifest "${extension_dir}/${module}/${MOSAIC_MODULE_MANIFEST_FILENAME}")

            if(EXISTS "${module_manifest}")
                mosaic_add_module_from_manifest("${module_manifest}" "${extension_name}" module_target)
                if(module_target)
                    list(APPEND targets ${module_target})
                endif()
            else()
                set(module_manifest "${extension_dir}/${MOSAIC_MODULE_MANIFEST_FILENAME}")
                if(EXISTS "${module_manifest}")
                    mosaic_add_module_from_manifest("${module_manifest}" "${extension_name}" module_target)
                    if(module_target)
                        list(APPEND targets ${module_target})
                    endif()
                else()
                    message(WARNING "[Extensions] Module manifest not found for ${module} in ${extension_dir}")
                endif()
            endif()
        endforeach()

        list(APPEND extension_outputs "${manifest}")
    endforeach()

    set(${OUT_MODULE_TARGETS} "${targets}" PARENT_SCOPE)
    set(${OUT_MANIFESTS} "${extension_outputs}" PARENT_SCOPE)
endfunction()

function(mosaic_discover_extensions EXTENSIONS_ROOT OUT_MODULE_TARGETS OUT_MANIFESTS)
    file(GLOB manifests CONFIGURE_DEPENDS "${EXTENSIONS_ROOT}/*/${MOSAIC_EXTENSION_MANIFEST_FILENAME}")
    file(GLOB module_manifests CONFIGURE_DEPENDS "${EXTENSIONS_ROOT}/*/*/${MOSAIC_MODULE_MANIFEST_FILENAME}")
    file(GLOB module_cmake_files CONFIGURE_DEPENDS "${EXTENSIONS_ROOT}/*/*/module.cmake")
    
    set(targets)
    set(extension_outputs)
    foreach(manifest IN LISTS manifests)
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${manifest}")
        
        # Check if manifest can be read
        if(NOT EXISTS "${manifest}")
            message(WARNING "[Extensions] Extension manifest does not exist: ${manifest}")
            continue()
        endif()
        
        file(READ "${manifest}" json)
        if(NOT json)
            message(WARNING "[Extensions] Failed to read extension manifest: ${manifest}")
            continue()
        endif()
        
        get_filename_component(extension_dir "${manifest}" DIRECTORY)
        get_filename_component(extension_name "${extension_dir}" NAME)

        # Validate extension JSON
        string(JSON extension_json_validation ERROR_VARIABLE extension_json_validation_error TYPE "${json}")

        if(extension_json_validation_error)
            message(WARNING "[Extensions] Invalid JSON format in extension manifest: ${manifest}")
            continue()
        endif()

        # Modules list
        string(JSON modules_length ERROR_VARIABLE modules_length_error LENGTH "${json}" modules)

        if(modules_length_error)
            message(WARNING "[Extensions] No 'modules' array found in extension manifest: ${manifest}")
            continue()
        endif()
        
        mosaic_parse_json_array(modules "${json}" modules)
        
        foreach(module IN LISTS modules)
            # Resolve module manifest path (allow either <dir>/<name>.module or <dir>/<name>/<name>.module)
            set(module_manifest "${extension_dir}/${module}/${MOSAIC_MODULE_MANIFEST_FILENAME}")

            if(EXISTS "${module_manifest}")
                mosaic_add_module_from_manifest("${module_manifest}" "${extension_name}" module_target)
                list(APPEND targets ${module_target})
            else()
                set(module_manifest "${extension_dir}/${MOSAIC_MODULE_MANIFEST_FILENAME}")

                if(EXISTS "${module_manifest}")
                    mosaic_add_module_from_manifest("${module_manifest}" "${extension_name}" module_target)
                    list(APPEND targets ${module_target})
                else()
                    message(WARNING "[Extensions] Module manifest not found for ${module} in ${extension_dir}")
                endif()
            endif()
        endforeach()

        list(APPEND extension_outputs "${manifest}")
    endforeach()

    set(${OUT_MODULE_TARGETS} "${targets}" PARENT_SCOPE)
    set(${OUT_MANIFESTS} "${extension_outputs}" PARENT_SCOPE)
endfunction()

function(mosaic_copy_extension_manifests_and_icons EXTENSIONS_SOURCE_DIR EXTENSIONS_DEST_DIR)
    if(NOT EXISTS "${EXTENSIONS_SOURCE_DIR}")
        return()
    endif()
    
    # Find all extension manifest files
    file(GLOB extension_manifests CONFIGURE_DEPENDS "${EXTENSIONS_SOURCE_DIR}/*/${MOSAIC_EXTENSION_MANIFEST_FILENAME}")
    
    foreach(manifest IN LISTS extension_manifests)
        get_filename_component(extension_dir "${manifest}" DIRECTORY)
        get_filename_component(extension_name "${extension_dir}" NAME)
        
        set(dest_extension_dir "${EXTENSIONS_DEST_DIR}/${extension_name}")
        
        # Copy the extension manifest file
        file(COPY "${manifest}" DESTINATION "${dest_extension_dir}")
        
        # Read the manifest to check for custom icon
        file(READ "${manifest}" extension_json)
        string(JSON icon ERROR_VARIABLE icon_error GET "${extension_json}" icon)

        if(NOT icon_error AND NOT icon STREQUAL "")
            set(extension_icon_custom "${extension_dir}/${icon}")

            if(EXISTS "${extension_icon_custom}")
                file(COPY "${extension_icon_custom}" DESTINATION "${dest_extension_dir}")
            endif()
        endif()
    endforeach()
endfunction()

function(mosaic_get_target_extensions TARGET_SOURCE_DIR OUT_EXTENSIONS)
    set(config_file "${TARGET_SOURCE_DIR}/extensions.json")
    
    if(NOT EXISTS "${config_file}")
        set(${OUT_EXTENSIONS} "" PARENT_SCOPE)
        return()
    endif()
    
    # Read and parse the target's extension configuration
    file(READ "${config_file}" config_json)
    if(NOT config_json)
        message(WARNING "[Extensions] Failed to read extension configuration: ${config_file}")
        set(${OUT_EXTENSIONS} "" PARENT_SCOPE)
        return()
    endif()
    
    # Validate JSON format
    string(JSON config_json_validation ERROR_VARIABLE config_json_validation_error TYPE "${config_json}")
    if(config_json_validation_error)
        message(WARNING "[Extensions] Invalid JSON format in extension configuration: ${config_file}")
        set(${OUT_EXTENSIONS} "" PARENT_SCOPE)
        return()
    endif()
    
    # Get extensions array
    string(JSON extensions_length ERROR_VARIABLE extensions_length_error LENGTH "${config_json}" extensions)
    if(extensions_length_error)
        message(WARNING "[Extensions] No 'extensions' array found in configuration: ${config_file}")
        set(${OUT_EXTENSIONS} "" PARENT_SCOPE)
        return()
    endif()
    
    mosaic_parse_json_array(target_extensions "${config_json}" extensions)
    set(${OUT_EXTENSIONS} "${target_extensions}" PARENT_SCOPE)
endfunction()

function(mosaic_resolve_extension_selectors SELECTORS ALL_MODULES OUT_MODULES)
    function(_mosaic_escape_regex OUT_VAR INPUT)
        set(_s "${INPUT}")
        string(REGEX REPLACE "([\\^\\$\\.\\*\\+\\?\\(\\)\\[\\]\\{\\}\\|])" "\\\\\\1" _s "${_s}")
        set(${OUT_VAR} "${_s}" PARENT_SCOPE)
    endfunction()

    set(result)

    foreach(selector IN LISTS SELECTORS)
        if(selector STREQUAL "")
            continue()
        endif()

        string(SUBSTRING "${selector}" 0 1 _first)
        set(op "include")
        set(token "${selector}")
        if(_first STREQUAL "-")
            set(op "exclude")
            string(SUBSTRING "${selector}" 1 -1 token)
        endif()

        if(token STREQUAL "")
            continue()
        endif()

        string(LENGTH "${token}" _len)
        math(EXPR _last "${_len} - 1")
        string(SUBSTRING "${token}" ${_last} 1 _last_char)

        if(_last_char STREQUAL "*")
            string(SUBSTRING "${token}" 0 ${_last} _prefix)
            if(_prefix STREQUAL "")
                set(_regex "^")
            else()
                string(LENGTH "${_prefix}" _prefix_len)
                math(EXPR _prefix_last "${_prefix_len} - 1")
                string(SUBSTRING "${_prefix}" ${_prefix_last} 1 _maybe_dot)
                _mosaic_escape_regex(_escaped_prefix "${_prefix}")
                if(_maybe_dot STREQUAL ".")
                    set(_boundary "")
                else()
                    set(_boundary "\\.")
                endif()
                set(_regex "^${_escaped_prefix}${_boundary}[^.]*($|\\.)")
            endif()
        else()
            _mosaic_escape_regex(_escaped_token "${token}")
            set(_regex "^${_escaped_token}($|\\.)")
        endif()

        foreach(module IN LISTS ALL_MODULES)
            if(module MATCHES "${_regex}")
                if(op STREQUAL "include")
                    if(NOT module IN_LIST result)
                        list(APPEND result "${module}")
                    endif()
                else()
                    list(REMOVE_ITEM result "${module}")
                endif()
            endif()
        endforeach()
    endforeach()

    set(${OUT_MODULES} "${result}" PARENT_SCOPE)
endfunction()

function(mosaic_configure_target_extensions TARGET_NAME EXTENSIONS_ROOT TARGET_SOURCE_DIR ALL_DISCOVERED_MODULES)
    mosaic_get_target_extensions("${TARGET_SOURCE_DIR}" target_extensions)
    
    if(NOT target_extensions)
        message(STATUS "[Extensions] No extensions configured for ${TARGET_NAME}")
        return()
    endif()
    
    set(target_modules)
    mosaic_resolve_extension_selectors("${target_extensions}" "${ALL_DISCOVERED_MODULES}" target_modules)
    
    # Link the filtered modules to the target
    if(target_modules AND TARGET ${TARGET_NAME})
        target_link_libraries(
            ${TARGET_NAME}
            PRIVATE
            ${target_modules}
        )
        # Only depend on the specific extension modules, not all extensions
        # This enables selective extension building based on extensions.json
        add_dependencies(${TARGET_NAME} ${target_modules})
        message(STATUS "[Extensions] Linked ${TARGET_NAME} with modules: ${target_modules}")
    endif()
endfunction()

function(mosaic_build_target_extensions TARGET_NAME EXTENSIONS_ROOT TARGET_SOURCE_DIR ALL_DISCOVERED_MODULES)
    mosaic_get_target_extensions("${TARGET_SOURCE_DIR}" target_extensions)
    
    if(NOT target_extensions)
        message(STATUS "[Extensions] No extensions configured for ${TARGET_NAME}")
        return()
    endif()
    
    set(target_modules)
    mosaic_resolve_extension_selectors("${target_extensions}" "${ALL_DISCOVERED_MODULES}" target_modules)
    
    # Add build dependencies for the filtered modules (no linking)
    if(target_modules AND TARGET ${TARGET_NAME})
        add_dependencies(${TARGET_NAME} ${target_modules})
        message(STATUS "[Extensions] Building ${TARGET_NAME} with modules: ${target_modules}")
    endif()
endfunction()

function(mosaic_link_all_extensions TARGET_NAME ALL_DISCOVERED_MODULES)
    if(ALL_DISCOVERED_MODULES AND TARGET ${TARGET_NAME})
        target_link_libraries(
            ${TARGET_NAME}
            PRIVATE
            ${ALL_DISCOVERED_MODULES}
        )
        add_dependencies(${TARGET_NAME} ${ALL_DISCOVERED_MODULES})
        message(STATUS "[Extensions] Linked ${TARGET_NAME} with all modules: ${ALL_DISCOVERED_MODULES}")
    endif()
endfunction()

function(mosaic_build_all_extensions TARGET_NAME ALL_DISCOVERED_MODULES)
    if(ALL_DISCOVERED_MODULES AND TARGET ${TARGET_NAME})
        add_dependencies(${TARGET_NAME} ${ALL_DISCOVERED_MODULES})
        message(STATUS "[Extensions] Building ${TARGET_NAME} with all modules: ${ALL_DISCOVERED_MODULES}")
    endif()
endfunction()

function(mosaic_setup_extension_copying_for_target TARGET_NAME TARGET_MODULES)
    # Determine destination directory based on target type
    get_target_property(target_type ${TARGET_NAME} TYPE)
    get_target_property(is_bundle ${TARGET_NAME} MACOSX_BUNDLE)
    
    if(is_bundle)
        set(extensions_dest_dir "$<TARGET_BUNDLE_DIR:${TARGET_NAME}>/Contents/Resources/Extensions")
    else()
        set(extensions_dest_dir "$<TARGET_FILE_DIR:${TARGET_NAME}>/Extensions")
    endif()
    
    # Get unique extension names to avoid duplicate copy commands
    set(unique_extensions)
    foreach(module IN LISTS TARGET_MODULES)
        # Determine if this is a root-level module or subdirectory module
        # Root-level modules: extension directory contains both extension and module manifests
        # Subdirectory modules: extension directory contains extension manifest, but module manifest is in subdirectory
        
        # Check source structure to determine root vs subdirectory
        set(potential_extension_source_dir "${MOSAIC_EXTENSIONS_ROOT}/${module}")

        if(EXISTS "${potential_extension_source_dir}/${MOSAIC_EXTENSION_MANIFEST_FILENAME}" AND EXISTS "${potential_extension_source_dir}/${MOSAIC_MODULE_MANIFEST_FILENAME}")
            # Root-level module: module name IS the extension name
            set(extension_name "${module}")
        else()
            # Subdirectory module: extract extension name by removing last part
            string(REGEX REPLACE "\\.[^.]*$" "" extension_name "${module}")
        endif()
        
        if(NOT extension_name IN_LIST unique_extensions)
            list(APPEND unique_extensions "${extension_name}")
        endif()
    endforeach()
    
    # Add copy commands to the existing {TARGET}Extensions target
    set(target_extensions_name "${TARGET_NAME}Extensions")

    foreach(extension_name IN LISTS unique_extensions)
        set(source_dir "${MOSAIC_BINARIES_DIRECTORY}/Extensions/${extension_name}")
        set(dest_dir "${extensions_dest_dir}/${extension_name}")
        
        # Add POST_BUILD copy command to the extensions target (not the main target)
        # This ensures copying happens when extensions are built, not when main target is built
        mosaic_get_copy_dir_if_newer_script(copy_script)

        add_custom_command(
            TARGET ${target_extensions_name} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -Dsrc=${source_dir} -Ddst=${dest_dir} -P "${copy_script}"
            COMMENT "Copying extension ${extension_name} to ${TARGET_NAME} if modified"
            VERBATIM
        )

        set_target_properties(
            ${target_extensions_name}
            PROPERTIES
            FOLDER "Mosaic/Utilities"
        )
    endforeach()
endfunction()

# extensions.json contract:
#   missing file     -> all extensions
#   "extensions": [] -> none
#   "extensions": ["*"] -> all
#   otherwise        -> selective include/exclude selectors (e.g. "Mosaic.UI.*", "-Mosaic.UI.Foo")
function(mosaic_configure_target_extensions_auto TARGET_NAME EXTENSIONS_ROOT TARGET_SOURCE_DIR ALL_DISCOVERED_MODULES)
    set(config_file "${TARGET_SOURCE_DIR}/extensions.json")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${config_file}")
    if(EXISTS "${config_file}")
        mosaic_get_target_extensions("${TARGET_SOURCE_DIR}" target_extensions)
        if(target_extensions)
            mosaic_configure_target_extensions("${TARGET_NAME}" "${EXTENSIONS_ROOT}" "${TARGET_SOURCE_DIR}" "${ALL_DISCOVERED_MODULES}")
        else()
            message(STATUS "[Extensions] No extensions configured for ${TARGET_NAME} (empty list)")
        endif()
    else()
        mosaic_link_all_extensions("${TARGET_NAME}" "${ALL_DISCOVERED_MODULES}")
    endif()
endfunction()

function(mosaic_build_target_extensions_auto TARGET_NAME EXTENSIONS_ROOT TARGET_SOURCE_DIR ALL_DISCOVERED_MODULES)
    set(config_file "${TARGET_SOURCE_DIR}/extensions.json")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${config_file}")
    if(EXISTS "${config_file}")
        mosaic_get_target_extensions("${TARGET_SOURCE_DIR}" target_extensions)
        if(target_extensions)
            mosaic_build_target_extensions("${TARGET_NAME}" "${EXTENSIONS_ROOT}" "${TARGET_SOURCE_DIR}" "${ALL_DISCOVERED_MODULES}")
        else()
            message(STATUS "[Extensions] No extensions configured for ${TARGET_NAME} (empty list)")
        endif()
    else()
        mosaic_build_all_extensions("${TARGET_NAME}" "${ALL_DISCOVERED_MODULES}")
    endif()
endfunction()

function(mosaic_copy_extension_runtime_files TARGET_NAME EXTENSIONS_SOURCE_DIR EXTENSIONS_DEST_DIR)
    if(NOT EXISTS "${EXTENSIONS_SOURCE_DIR}")
        return()
    endif()
    
    # Find all extension manifest files
    file(GLOB extension_manifests CONFIGURE_DEPENDS "${EXTENSIONS_SOURCE_DIR}/*/${MOSAIC_EXTENSION_MANIFEST_FILENAME}")
    
    foreach(manifest IN LISTS extension_manifests)
        get_filename_component(extension_dir "${manifest}" DIRECTORY)
        get_filename_component(extension_name "${extension_dir}" NAME)
        
        set(dest_extension_dir "${EXTENSIONS_DEST_DIR}/${extension_name}")
        
        # Create the destination directory first
        add_custom_command(
            TARGET ${TARGET_NAME} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E make_directory "${dest_extension_dir}"
            VERBATIM
        )
        
        # Filter and copy the extension manifest file with only platform-compatible modules
        file(READ "${manifest}" extension_json)
        
        # Determine current platform
        set(current_platform "")
        if(APPLE)
            set(current_platform "macOS")
        elseif(WIN32)
            set(current_platform "Windows")
        elseif(UNIX)
            set(current_platform "Linux")
        endif()
        
        # Parse modules array and filter by platform compatibility
        string(JSON modules_length ERROR_VARIABLE modules_length_error LENGTH "${extension_json}" modules)
        set(filtered_modules)
        
        if(NOT modules_length_error AND modules_length GREATER 0)
            math(EXPR modules_last "${modules_length} - 1")

            foreach(module_index RANGE 0 ${modules_last})
                string(JSON module_name ERROR_VARIABLE module_name_error GET "${extension_json}" modules ${module_index})
                
                if(NOT module_name_error)
                    set(module_manifest "${extension_dir}/${module_name}/${MOSAIC_MODULE_MANIFEST_FILENAME}")
                    set(include_module TRUE)
                    
                    # Check if module has platform restrictions
                    if(EXISTS "${module_manifest}")
                        file(READ "${module_manifest}" module_json)
                        string(JSON module_platforms_length ERROR_VARIABLE module_platforms_error LENGTH "${module_json}" platforms)
                        
                        if(NOT module_platforms_error AND module_platforms_length GREATER 0)
                            # Module has platform restrictions, check compatibility
                            set(module_platforms)
                            math(EXPR platforms_last "${module_platforms_length} - 1")

                            foreach(platform_index RANGE 0 ${platforms_last})
                                string(JSON platform ERROR_VARIABLE platform_error GET "${module_json}" platforms ${platform_index})

                                if(NOT platform_error)
                                    list(APPEND module_platforms "${platform}")
                                endif()
                            endforeach()
                            
                            # Check if current platform is supported
                            if(current_platform AND module_platforms)
                                list(FIND module_platforms "${current_platform}" platform_index)

                                if(platform_index EQUAL -1)
                                    set(include_module FALSE)
                                    message(STATUS "[Extensions] Filtering out module ${module_name} from extension ${extension_name} (platform ${current_platform} not in declared platforms: ${module_platforms})")
                                endif()
                            endif()
                        endif()
                    endif()
                    
                    # Add module to filtered list if compatible
                    if(include_module)
                        list(APPEND filtered_modules "${module_name}")
                    endif()
                endif()
            endforeach()
        endif()
        
        # Create filtered extension manifest
        set(filtered_manifest "${CMAKE_CURRENT_BINARY_DIR}/filtered_${extension_name}_${MOSAIC_EXTENSION_MANIFEST_FILENAME}")
        
        # Build filtered modules array as JSON string manually
        set(modules_json "[")
        set(first_module TRUE)
        foreach(filtered_module IN LISTS filtered_modules)
            if(first_module)
                set(first_module FALSE)
            else()
                string(APPEND modules_json ",")
            endif()
            string(APPEND modules_json "\"${filtered_module}\"")
        endforeach()
        string(APPEND modules_json "]")
        
        # Replace modules array in the original JSON
        string(JSON filtered_json SET "${extension_json}" modules "${modules_json}")
        
        # Write filtered manifest to temporary file
        file(WRITE "${filtered_manifest}" "${filtered_json}")
        
        # Copy the filtered extension manifest file
        add_custom_command(
            TARGET ${TARGET_NAME} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "${filtered_manifest}" "${dest_extension_dir}/${MOSAIC_EXTENSION_MANIFEST_FILENAME}"
            VERBATIM
        )
        
        # Check for custom icon using already-read manifest data
        string(JSON icon ERROR_VARIABLE icon_error GET "${extension_json}" icon)

        if(NOT icon_error AND NOT icon STREQUAL "")
            set(extension_icon_custom "${extension_dir}/${icon}")

            if(EXISTS "${extension_icon_custom}")
                add_custom_command(
                    TARGET ${TARGET_NAME} POST_BUILD
                    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${extension_icon_custom}" "${dest_extension_dir}/"
                    VERBATIM
                )
            endif()
        endif()
    endforeach()
endfunction()

function(mosaic_setup_target_extensions_auto TARGET_NAME)
    # Check if target has local extensions.json configuration
    get_target_property(target_source_dir ${TARGET_NAME} SOURCE_DIR)
    set(config_file "${target_source_dir}/extensions.json")
    
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${config_file}")
    
    # Create target-specific extension target
    set(target_extensions_name "${TARGET_NAME}Extensions")
    set(target_modules)

    if(EXISTS "${config_file}")
        mosaic_get_target_extensions("${target_source_dir}" target_extensions)

        if(NOT target_extensions)
            message(STATUS "[Extensions] Target ${TARGET_NAME} using no extensions (empty list in ${config_file})")
            return()
        endif()

        mosaic_resolve_extension_selectors("${target_extensions}" "${MOSAIC_DISCOVERED_MODULES}" target_modules)
        message(STATUS "[Extensions] Target ${TARGET_NAME} using extensions from ${config_file}")
    else()
        set(target_modules ${MOSAIC_DISCOVERED_MODULES})
        message(STATUS "[Extensions] Target ${TARGET_NAME} using all available extensions (no extensions.json found)")
    endif()

    if(target_modules)
        add_custom_target(${target_extensions_name})
        add_dependencies(${target_extensions_name} ${target_modules})
        add_dependencies(${TARGET_NAME} ${target_extensions_name})
        mosaic_setup_extension_copying_for_target("${TARGET_NAME}" "${target_modules}")
        message(STATUS "[Extensions] ${TARGET_NAME} -> ${target_extensions_name} -> modules: ${target_modules}")
    endif()
endfunction()
