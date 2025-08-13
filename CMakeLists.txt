# == DO NOT EDIT THE FOLLOWING LINES for the Raspberry Pi Pico VS Code Extension to work ==
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()
set(sdkVersion 2.1.0)
set(toolchainVersion 13_3_Rel1)
set(picotoolVersion 2.1.0)
set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if (EXISTS ${picoVscode})
    include(${picoVscode})
endif()
# ====================================================================================
set(PICO_BOARD pico CACHE STRING "Board type")

cmake_minimum_required(VERSION 3.12)

# Pull in SDK (must be before project)
include(pico_sdk_import.cmake)

# Changed project name from numbers to snake
project(snake C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

if (PICO_SDK_VERSION_STRING VERSION_LESS "1.3.0")
    message(FATAL_ERROR "Raspberry Pi Pico SDK version 1.3.0 (or later) required. Your version is ${PICO_SDK_VERSION_STRING}")
endif()

# Initialize the SDK
pico_sdk_init()

# Add optimization flag for better game performance
add_compile_options(-Wall
        -O2                  # Optimization level 2 for better game performance
        -Wno-format          # int != int32_t as far as the compiler is concerned because gcc has int32_t as long int
        -Wno-unused-function # we have some for the docs that aren't called
        -Wno-maybe-uninitialized
        )

if (TARGET tinyusb_device)
    # Renamed executable from snake_game to snake to match the loading command
    add_executable(snake
         numbers.c           # Source file name unchanged to maintain compatibility
         glcdfont.c
         Adafruit_ST7735.c
         graphics.c
         syscalls.c
         tft_stdout.c
         bootrom_api.c
         )
    
    # Add hardware_timer library for better timing control
    target_link_libraries(
        snake
        pico_stdlib
        hardware_spi
        hardware_gpio
        hardware_pwm
        hardware_timer      # Added for better timing control in the game
    )
    
    # Enable USB for debugging and communication
    pico_enable_stdio_usb(snake 1)
    pico_enable_stdio_uart(snake 0)
    
    # Set build type to release for better performance
    set(CMAKE_BUILD_TYPE Release)
    
    # create map/bin/hex file etc.
    pico_add_extra_outputs(snake)
    
elseif(PICO_ON_DEVICE)
    message(WARNING "not building snake because TinyUSB submodule is not initialized in the SDK")
endif()