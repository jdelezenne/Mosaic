FetchContent_Declare(
    glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG 3.4
    GIT_SHALLOW TRUE
)

FetchContent_MakeAvailable(glfw)

set_target_properties(
    glfw PROPERTIES
    FOLDER "Externals/glfw"
)

set_target_properties(
    uninstall PROPERTIES
    FOLDER "Externals/glfw"
)

set_target_properties(
    update_mappings PROPERTIES
    FOLDER "Externals/glfw"
)

mosaic_register_external_library("GLFW" "Multi-platform library for OpenGL")

# Suppress warnings for GLFW libraries
suppress_external_warnings(glfw)
if(TARGET uninstall)
    suppress_external_warnings(uninstall)
endif()
if(TARGET update_mappings)
    suppress_external_warnings(update_mappings)
endif()
