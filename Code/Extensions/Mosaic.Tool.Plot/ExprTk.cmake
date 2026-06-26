mosaic_register_external_library("ExprTk" "Mathematical expression parsing and evaluation")

include(FetchContent)
FetchContent_Declare(
    exprtk
    GIT_REPOSITORY https://github.com/ArashPartow/exprtk.git
    GIT_TAG master
)

FetchContent_MakeAvailable(exprtk)

add_library(
    exprtk
    INTERFACE
)

target_include_directories(
    exprtk
    INTERFACE
    ${exprtk_SOURCE_DIR}
)

set_target_properties(
    exprtk
    PROPERTIES
        FOLDER "Externals/exprtk"
)
