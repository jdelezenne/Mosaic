# nlohmann/json

mosaic_register_external_library("nlohmann/json" "JSON library for modern C++")

FetchContent_Declare(
    nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG v3.11.3
)

set(JSON_BuildTests OFF CACHE BOOL "" FORCE)
set(JSON_Install OFF CACHE BOOL "" FORCE)
set(JSON_MultipleHeaders OFF CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(nlohmann_json)

target_compile_definitions(
    nlohmann_json
    INTERFACE
    JSON_NOEXCEPTION
)
