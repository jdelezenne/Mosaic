mosaic_register_external_library("LZMA SDK" "7-Zip LZMA compression SDK")

include(FetchContent)
FetchContent_Declare(
    lzma_sdk
    URL https://www.7-zip.org/a/lzma2501.7z
)

FetchContent_MakeAvailable(lzma_sdk)

set(LZMA_SDK_SOURCE_DIR ${lzma_sdk_SOURCE_DIR})

add_library(
    lzma
    STATIC
    ${LZMA_SDK_SOURCE_DIR}/C/7zStream.c
    ${LZMA_SDK_SOURCE_DIR}/C/Alloc.c
    ${LZMA_SDK_SOURCE_DIR}/C/CpuArch.c
    ${LZMA_SDK_SOURCE_DIR}/C/Delta.c
    ${LZMA_SDK_SOURCE_DIR}/C/LzFind.c
    ${LZMA_SDK_SOURCE_DIR}/C/LzFindOpt.c
    ${LZMA_SDK_SOURCE_DIR}/C/LzFindMt.c
    ${LZMA_SDK_SOURCE_DIR}/C/LzmaDec.c
    ${LZMA_SDK_SOURCE_DIR}/C/LzmaEnc.c
    ${LZMA_SDK_SOURCE_DIR}/C/LzmaLib.c
    ${LZMA_SDK_SOURCE_DIR}/C/Lzma2Dec.c
    ${LZMA_SDK_SOURCE_DIR}/C/Lzma2DecMt.c
    ${LZMA_SDK_SOURCE_DIR}/C/7zCrc.c
    ${LZMA_SDK_SOURCE_DIR}/C/7zCrcOpt.c
    ${LZMA_SDK_SOURCE_DIR}/C/Threads.c
    ${LZMA_SDK_SOURCE_DIR}/C/MtDec.c
    ${LZMA_SDK_SOURCE_DIR}/C/MtCoder.c
    ${LZMA_SDK_SOURCE_DIR}/C/Bra.c
    ${LZMA_SDK_SOURCE_DIR}/C/Bra86.c
    ${LZMA_SDK_SOURCE_DIR}/C/BraIA64.c
    ${LZMA_SDK_SOURCE_DIR}/C/Xz.c
    ${LZMA_SDK_SOURCE_DIR}/C/XzDec.c
    ${LZMA_SDK_SOURCE_DIR}/C/XzIn.c
    ${LZMA_SDK_SOURCE_DIR}/C/XzCrc64.c
    ${LZMA_SDK_SOURCE_DIR}/C/XzCrc64Opt.c
    ${LZMA_SDK_SOURCE_DIR}/C/Sha256.c
    ${LZMA_SDK_SOURCE_DIR}/C/Sha256Opt.c
)

target_include_directories(
    lzma
    PUBLIC
    ${LZMA_SDK_SOURCE_DIR}/C
)

set_target_properties(
    lzma
    PROPERTIES
    FOLDER "Externals/LZMA"
)

find_package(Threads REQUIRED)
target_link_libraries(
    lzma
    PRIVATE
    Threads::Threads
)
