cmake_minimum_required(VERSION 3.16)
project(wsup LANGUAGES C CXX)

add_compile_options(
    -mcpu=750
    -meabi
    -mhard-float
    -fno-threadsafe-statics
    -ffunction-sections
    -fdata-sections
    $<$<COMPILE_LANGUAGE:CXX>:-fno-rtti>
)



set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_compile_definitions(
    __WIIU__
    __BIG_ENDIAN__
    BIG_ENDIAN=4321
    BYTE_ORDER=4321
    PKSM_CORE_DISABLE_CURL
    _PKSMCORE_DISABLE_THREAD_SAFETY
)

file(GLOB_RECURSE PKSM_CORE_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/../refs/PKSM/core/source/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../refs/PKSM/core/source/*.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/../refs/PKSM/core/memecrypto/*.c"
)

file(GLOB_RECURSE APP_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
)

add_executable(wsup ${APP_SOURCES} ${PKSM_CORE_SOURCES})

target_include_directories(wsup PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/../refs/PKSM/core/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/../refs/PKSM/core/include/enums"
    "${CMAKE_CURRENT_SOURCE_DIR}/../refs/PKSM/core/include/personal"
    "${CMAKE_CURRENT_SOURCE_DIR}/../refs/PKSM/core/include/pkx"
    "${CMAKE_CURRENT_SOURCE_DIR}/../refs/PKSM/core/include/sav"
    "${CMAKE_CURRENT_SOURCE_DIR}/../refs/PKSM/core/include/utils"
    "${CMAKE_CURRENT_SOURCE_DIR}/../refs/PKSM/core/include/wcx"
    "${CMAKE_CURRENT_SOURCE_DIR}/../refs/PKSM/core/memecrypto"
    "${CMAKE_CURRENT_SOURCE_DIR}/../refs/PKSM/core/pcg-cpp/include"
)

find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2 SDL2_image SDL2_ttf)
pkg_check_modules(CURL REQUIRED IMPORTED_TARGET libcurl)

target_link_libraries(wsup PRIVATE
    PkgConfig::SDL2
    PkgConfig::CURL
    mocha
    wut
)

target_compile_options(wsup PRIVATE -ffunction-sections -fdata-sections)
target_link_options(wsup PRIVATE -Wl,--gc-sections)

wut_create_rpx(wsup)
wut_create_wuhb(wsup
    NAME "WSUP"
    SHORTNAME "WSUP"
    AUTHOR "AtomicRacer08"
    ICON "${CMAKE_CURRENT_SOURCE_DIR}/assets/icon.png"
    TVSPLASH "${CMAKE_CURRENT_SOURCE_DIR}/assets/splash_tv.png"
    DRCSPLASH "${CMAKE_CURRENT_SOURCE_DIR}/assets/splash_drc.png"
    ROMFS "${CMAKE_CURRENT_SOURCE_DIR}/romfs"
)

add_custom_command(TARGET wsup_wuhb POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_BINARY_DIR}/wsup.wuhb"
        "${CMAKE_CURRENT_SOURCE_DIR}/../Apps/wsup.wuhb"
)

