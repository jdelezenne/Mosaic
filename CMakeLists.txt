cmake_minimum_required(VERSION 4.2)

project(
    Mosaic
    LANGUAGES C CXX
)

# Set output directories
set(MOSAIC_BINARIES_ROOT_DIRECTORY "${CMAKE_SOURCE_DIR}/Binaries")
set(MOSAIC_BINARIES_DIRECTORY "${MOSAIC_BINARIES_ROOT_DIRECTORY}/${CMAKE_SYSTEM_NAME}/$<CONFIG>")

# Clang-Tidy integration
option(ENABLE_CLANG_TIDY "Enable clang-tidy static analysis" OFF)

if(ENABLE_CLANG_TIDY)
    find_program(CLANG_TIDY_EXE NAMES clang-tidy)
    if(CLANG_TIDY_EXE)
        message(STATUS "clang-tidy found: ${CLANG_TIDY_EXE}")
        set(CMAKE_CXX_CLANG_TIDY "${CLANG_TIDY_EXE}")
        set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
    else()
        message(WARNING "clang-tidy requested but not found. Disable ENABLE_CLANG_TIDY or install clang-tidy.")
    endif()
endif()

add_subdirectory(Code)

add_custom_target(
    lint
    COMMAND ${CMAKE_COMMAND} -E echo "Running clang-tidy on project sources..."
    COMMAND ${CMAKE_COMMAND} -E env CLANG_TIDY_CONFIG_FILE=${CMAKE_SOURCE_DIR}/.clang-tidy ${CMAKE_COMMAND} -P ${CMAKE_SOURCE_DIR}/Code/CMake/RunClangTidy.cmake
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
    COMMENT "Static analysis via clang-tidy"
)

set_target_properties(
    lint
    PROPERTIES
    FOLDER "Mosaic/Utilities"
)
