# Invoke clang-tidy across compile_commands.json, excluding external/generated directories

if(NOT EXISTS "${CMAKE_BINARY_DIR}/compile_commands.json")
    message(FATAL_ERROR "compile_commands.json not found. Enable CMAKE_EXPORT_COMPILE_COMMANDS or ENABLE_CLANG_TIDY.")
endif()

set(HEADER_FILTER "^(?!.*(Binaries|Build|Code/CMake|Scripts)).*")

# Prefer user-specified CMAKE_CXX_CLANG_TIDY if provided, otherwise find on PATH
if(DEFINED CMAKE_CXX_CLANG_TIDY AND EXISTS "${CMAKE_CXX_CLANG_TIDY}")
    set(CLANG_TIDY_EXE "${CMAKE_CXX_CLANG_TIDY}")
else()
    find_program(CLANG_TIDY_EXE NAMES clang-tidy REQUIRED)
endif()

execute_process(
    COMMAND ${CLANG_TIDY_EXE}
            -p "${CMAKE_BINARY_DIR}"
            -header-filter=${HEADER_FILTER}
            -warnings-as-errors=*
            -quiet
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
)
