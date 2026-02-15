cmake_minimum_required(VERSION 3.13)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# == DO NOT EDIT THE FOLLOWING LINES for the Raspberry Pi Pico VS Code Extension to work ==
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()
set(sdkVersion 2.2.0)
set(toolchainVersion 14_2_Rel1)
set(picotoolVersion 2.2.0-a4)
set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if (EXISTS ${picoVscode})
    include(${picoVscode})
endif()
# ====================================================================================

# Fix GCC 14.2 toolchain issues with -O3 optimization by using -Os in Release builds
if(CMAKE_BUILD_TYPE STREQUAL "Release")
    string(REPLACE "-O3" "-Os" CMAKE_C_FLAGS_RELEASE "${CMAKE_C_FLAGS_RELEASE}")
    string(REPLACE "-O3" "-Os" CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE}")
endif()

# Set the board type. This is used by the Raspberry Pi Pico VS Code Extension to determine which board to flash to.
set(PICO_BOARD waveshare_rp2040_zero CACHE STRING "Board type")

# Pull in Raspberry Pi Pico SDK (must be before project)
include(cmake/pico_sdk_import.cmake)

# Include UF2 copy utilities
include(cmake/copy_uf2.cmake)

# Set the project name and languages
project(quadrature-encoder-emulator C CXX ASM)

# Initialise the Raspberry Pi Pico SDK
pico_sdk_init()

# Add executable. Default name is the project name, version 0.1
add_executable(quadrature-encoder-emulator 
    src/main.c 
    src/embedded_cli.c
    src/encoder_core.c
)

# Configure TinyUSB to disable audio device class (not needed for this project)
target_compile_definitions(quadrature-encoder-emulator PRIVATE
    CFG_TUD_AUDIO=0
)

pico_set_program_name(quadrature-encoder-emulator "quadrature-encoder-emulator")
pico_set_program_version(quadrature-encoder-emulator "0.1")

# Modify the below lines to enable/disable output over UART/USB
pico_enable_stdio_uart(quadrature-encoder-emulator 0)
pico_enable_stdio_usb(quadrature-encoder-emulator 1)

# Add the standard include files to the build
target_include_directories(quadrature-encoder-emulator PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/include
)

# Add any user requested libraries
target_link_libraries(quadrature-encoder-emulator 
    pico_stdlib
    pico_multicore
    hardware_timer
    hardware_clocks
)

# Create map/bin/hex file etc.
pico_add_extra_outputs(quadrature-encoder-emulator)

# Enable automatic UF2 copy to connected Pico in BOOTSEL mode
copy_uf2_to_pico(quadrature-encoder-emulator)
