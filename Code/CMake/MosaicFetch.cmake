include(FetchContent)

option(MOSAIC_OFFLINE "Disable network and require local sources for externals" OFF)
set(MOSAIC_VENDOR_DIR "" CACHE PATH "Base directory containing vendored external sources (optional)")

if(MOSAIC_OFFLINE)
    set(FETCHCONTENT_FULLY_DISCONNECTED ON CACHE BOOL "" FORCE)
    set(FETCHCONTENT_UPDATES_DISCONNECTED ON CACHE BOOL "" FORCE)
endif()

function(mosaic_fetch_content_make_available NAME)
    # Usage:
    #   mosaic_fetch_content_make_available(<name>
    #       URL <url> | GIT_REPOSITORY <repo> [GIT_TAG <tag>] [...]
    #       [SOURCE_SUBDIR <path-within-source>]
    #   )
    set(options)
    set(oneValueArgs SOURCE_SUBDIR)
    set(multiValueArgs ARGS)
    cmake_parse_arguments(ARG "${options}" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})

    string(TOUPPER "${NAME}" NAME_UPPER)

    if(MOSAIC_OFFLINE)
        if(MOSAIC_VENDOR_DIR AND EXISTS "${MOSAIC_VENDOR_DIR}/${NAME}")
            set(FETCHCONTENT_SOURCE_DIR_${NAME_UPPER} "${MOSAIC_VENDOR_DIR}/${NAME}" CACHE PATH "" FORCE)
        endif()
        # Allow manual override from cache/init cache too
        # If neither provided and not configured before, we'll still rely on cmake cache if present
    endif()

    if(NOT ARG_ARGS)
        message(FATAL_ERROR "mosaic_fetch_content_make_available(${NAME}) missing ARGS: provide FetchContent_Declare arguments via ARGS")
    endif()

    # Declare and make available
    FetchContent_Declare(${NAME} ${ARG_ARGS})
    FetchContent_MakeAvailable(${NAME})

    # If user specified a SOURCE_SUBDIR, expose *_SOURCE_DIR to that location for convenience
    if(ARG_SOURCE_SUBDIR)
        # Compute the subdir inside the fetched source
        set(${NAME}_SOURCE_DIR "${${NAME}_SOURCE_DIR}/${ARG_SOURCE_SUBDIR}" PARENT_SCOPE)
    endif()
endfunction()


