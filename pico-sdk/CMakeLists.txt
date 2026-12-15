cmake_minimum_required(VERSION 3.13)

# --- Flash size of the board (MB). video.bin + ~150 KB of code must fit. -------------------
# The bundled video is 3.0 MB, so the safe default of 4 works on any RP2350 board; raise it
# (e.g. -DFLASH_SIZE_MB=16) if your board has more and you want a bigger/better-quality video.
set(FLASH_SIZE_MB 4 CACHE STRING "Board flash size in MB")
math(EXPR PICO_FLASH_SIZE_BYTES "${FLASH_SIZE_MB} * 1024 * 1024")

set(PICO_BOARD pico2 CACHE STRING "Board type")   # RP2350 generic; our pins are in board_config.h
set(VIDEO_BIN ${CMAKE_CURRENT_LIST_DIR}/video.bin CACHE FILEPATH "Video container to embed")

include(pico_sdk_import.cmake)
project(video_player C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
pico_sdk_init()

# --- JPEG decoder (fetched at configure time) ---------------------------------------------
include(FetchContent)
FetchContent_Declare(jpegdec
    GIT_REPOSITORY https://github.com/bitbank2/JPEGDEC.git
    GIT_TAG        ff585f2fd2bdc2c5776a368aaae818071e1b60a5)
FetchContent_GetProperties(jpegdec)
if(NOT jpegdec_POPULATED)
    FetchContent_Populate(jpegdec)
endif()

add_library(jpegdec STATIC ${jpegdec_SOURCE_DIR}/src/JPEGDEC.cpp)
target_include_directories(jpegdec PUBLIC ${jpegdec_SOURCE_DIR}/src)
# __LINUX__ makes JPEGDEC use plain libc headers instead of Arduino.h
target_compile_definitions(jpegdec PUBLIC __LINUX__)
target_link_libraries(jpegdec PUBLIC pico_stdlib)

# --- Firmware -------------------------------------------------------------------------------
add_executable(video_player
    src/main.cpp
    src/lcd.c
    src/video_data.S)

set_source_files_properties(src/video_data.S PROPERTIES
    COMPILE_DEFINITIONS "VIDEO_BIN_PATH=\"${VIDEO_BIN}\""
    OBJECT_DEPENDS ${VIDEO_BIN})

target_include_directories(video_player PRIVATE src)
target_link_libraries(video_player PRIVATE pico_stdlib hardware_spi hardware_gpio jpegdec)
target_compile_options(video_player PRIVATE -O2)

pico_enable_stdio_usb(video_player 1)
pico_enable_stdio_uart(video_player 0)
pico_add_extra_outputs(video_player)
