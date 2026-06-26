find_package(PkgConfig QUIET)

if(PkgConfig_FOUND)
    pkg_check_modules(PC_AVFORMAT QUIET IMPORTED_TARGET libavformat)
    pkg_check_modules(PC_AVCODEC  QUIET IMPORTED_TARGET libavcodec)
    pkg_check_modules(PC_AVUTIL   QUIET IMPORTED_TARGET libavutil)
    pkg_check_modules(PC_SWSCALE  QUIET IMPORTED_TARGET libswscale)
    pkg_check_modules(PC_SWRESAMPLE QUIET IMPORTED_TARGET libswresample)

    set(_ffmpeg_targets)
    if(PC_AVFORMAT_FOUND)
        list(APPEND _ffmpeg_targets PkgConfig::PC_AVFORMAT)
    endif()
    if(PC_AVCODEC_FOUND)
        list(APPEND _ffmpeg_targets PkgConfig::PC_AVCODEC)
    endif()
    if(PC_AVUTIL_FOUND)
        list(APPEND _ffmpeg_targets PkgConfig::PC_AVUTIL)
    endif()
    if(PC_SWSCALE_FOUND)
        list(APPEND _ffmpeg_targets PkgConfig::PC_SWSCALE)
    endif()
    if(PC_SWRESAMPLE_FOUND)
        list(APPEND _ffmpeg_targets PkgConfig::PC_SWRESAMPLE)
    endif()

    if(_ffmpeg_targets)
        target_link_libraries(${MOSAIC_CURRENT_MODULE_TARGET} PRIVATE ${_ffmpeg_targets})
    endif()
endif()

if(NOT _ffmpeg_targets)
    if(APPLE)
        list(APPEND CMAKE_PREFIX_PATH 
            "/opt/homebrew"
            "/usr/local"
        )
    endif()

    find_path(FFMPEG_INCLUDE_DIR libavformat/avformat.h
        PATH_SUFFIXES include
        HINTS ${CMAKE_PREFIX_PATH}
    )
    find_library(FFMPEG_AVFORMAT avformat HINTS ${CMAKE_PREFIX_PATH} PATH_SUFFIXES lib)
    find_library(FFMPEG_AVCODEC  avcodec  HINTS ${CMAKE_PREFIX_PATH} PATH_SUFFIXES lib)
    find_library(FFMPEG_AVUTIL   avutil   HINTS ${CMAKE_PREFIX_PATH} PATH_SUFFIXES lib)
    find_library(FFMPEG_SWSCALE  swscale  HINTS ${CMAKE_PREFIX_PATH} PATH_SUFFIXES lib)
    find_library(FFMPEG_SWRESAMPLE swresample HINTS ${CMAKE_PREFIX_PATH} PATH_SUFFIXES lib)

    if(FFMPEG_INCLUDE_DIR)
        target_include_directories(${MOSAIC_CURRENT_MODULE_TARGET} PRIVATE ${FFMPEG_INCLUDE_DIR})
    endif()
    set(_ffmpeg_libs)
    foreach(lib IN ITEMS FFMPEG_AVFORMAT FFMPEG_AVCODEC FFMPEG_AVUTIL FFMPEG_SWSCALE FFMPEG_SWRESAMPLE)
        if(${lib})
            list(APPEND _ffmpeg_libs ${${lib}})
        endif()
    endforeach()
    if(_ffmpeg_libs)
        target_link_libraries(${MOSAIC_CURRENT_MODULE_TARGET} PRIVATE ${_ffmpeg_libs})
    else()
        message(WARNING "FFmpeg libraries not found; VideoFFmpeg module will build but won't link to FFmpeg until installed.")
    endif()
endif()
