cmake_minimum_required(VERSION 3.13)

include(/home/paul/pico/pico-sdk/external/pico_sdk_import.cmake)

project(kb_tester C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

pico_sdk_init()

add_executable(kb_tester
        src/main.c
        src/char_to_hid.c
        src/usb_descriptors.c
)

target_include_directories(kb_tester PRIVATE
        ${CMAKE_CURRENT_LIST_DIR}/include
)

# TinyUSB for USB device stack
target_link_libraries(kb_tester
        pico_stdlib
        tinyusb_device
        tinyusb_board
)

# Disable USB stdio (we're a keyboard device), enable UART for debug
pico_enable_stdio_usb(kb_tester 0)
pico_enable_stdio_uart(kb_tester 1)

# Create map/bin/hex/uf2 file etc.
pico_add_extra_outputs(kb_tester)
