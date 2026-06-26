find_package(PkgConfig REQUIRED)
find_package(Threads REQUIRED)
find_package(SQLite3 REQUIRED)

set(SOURCES
    Sources/Mosaic/Server/HttpServer.cpp
    Sources/Mosaic/Server/MarketplaceService.cpp
    Sources/Mosaic/Server/SqliteDatabase.cpp
    Sources/Mosaic/Server/PackageManager.cpp
    Sources/Mosaic/Server/RestApiHandler.cpp
    Sources/Mosaic/Server/BrowserUiHandler.cpp
    Sources/Mosaic/Server/ServerCore.cpp
    Sources/Mosaic/Server/ServerConfig.cpp
    Sources/Mosaic/Server/SmtpServer.cpp
    Sources/Mosaic/Server/PasswordHasher.cpp
)

add_library(
    MosaicServerCore
    STATIC
    ${SOURCES}
)

mosaic_setup_target(MosaicServerCore)

target_include_directories(
    MosaicServerCore 
    PUBLIC
    Sources
)

target_include_directories(
    MosaicServerCore
    PUBLIC
        ${LIBSODIUM_INCLUDE_DIRS}
)

if(LIBSODIUM_LIBRARY_DIRS)
    target_link_directories(
        MosaicServerCore
        PUBLIC
            ${LIBSODIUM_LIBRARY_DIRS}
    )
endif()

target_link_libraries(
    MosaicServerCore
    PUBLIC
        MosaicCore
        Threads::Threads
        SQLite::SQLite3
        ${LIBSODIUM_LIBRARIES}
)

# Fallback: if pkg-config didn't provide a library path, try find_library
if(NOT LIBSODIUM_LIBRARIES)
    find_library(SODIUM_LIBRARY NAMES sodium)
    if(SODIUM_LIBRARY)
        target_link_libraries(MosaicServerCore PUBLIC ${SODIUM_LIBRARY})
    endif()
endif()

# Fallback: if pkg-config didn't provide include dirs, try find_path for headers
if(NOT LIBSODIUM_INCLUDE_DIRS)
    find_path(SODIUM_INCLUDE_DIR sodium.h
        PATHS /opt/homebrew/include /usr/local/include /usr/include
    )
    if(SODIUM_INCLUDE_DIR)
        target_include_directories(MosaicServerCore PUBLIC ${SODIUM_INCLUDE_DIR})
    endif()
endif()

set_target_properties(
    MosaicServerCore
    PROPERTIES
    FOLDER "Mosaic/Server"
)

# Minimal HTTP server-only target for consumers that don't need full ServerCore
add_library(
    MosaicServerHttp
    STATIC
        Sources/Mosaic/Server/HttpServer.cpp
)

mosaic_setup_target(MosaicServerHttp)

target_include_directories(
    MosaicServerHttp
    PUBLIC
        Sources
)

target_link_libraries(
    MosaicServerHttp
    PUBLIC
        MosaicCore
        Threads::Threads
)

set_target_properties(
    MosaicServerHttp
    PROPERTIES
    FOLDER "Mosaic/Server"
)
