cmake_minimum_required(VERSION 3.22)

#
# This file is generated only once,
# and is not re-generated if converter is called multiple times.
#
# User is free to modify the file as much as necessary
#

# Setup compiler settings
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)


# Define the build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug")
endif()

# Set the project name
set(CMAKE_PROJECT_NAME Vimot_H563RITX_Professional)

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# Select the protocol/transport owner at configure time:
# 0 = FreeModbus fallback, 1 = custom ModbusEngine.
set(MODBUS_ENGINE_ACTIVE "1" CACHE STRING "Active Modbus engine (0=FreeModbus, 1=custom)")
set(MODBUS_ENGINE_FORCE_FIXED_COMM "0" CACHE STRING "Force custom Modbus communication settings (0/1)")
set(MODBUS_AUTOBAUD_ENABLE "0" CACHE STRING "Enable Milestone E autobaud startup (0/1)")
set(MODBUS_AUTOBAUD_V2_PORT_ENABLE "0" CACHE STRING "Compile dormant M4 USART3 transaction adapter (0/1)")
set(MODBUS_AUTOBAUD_V2_CAPTURE_ENABLE "0" CACHE STRING "Compile dormant M5 TIM2 PC4 async capture adapter (0/1)")
set(MODBUS_AUTOBAUD_V2_FRAMING_ENABLE "0" CACHE STRING "Compile dormant M6 passive Modbus RTU evidence and handoff (0/1)")
set(MODBUS_AUTOBAUD_V2_ENABLE "0" CACHE STRING "Enable nonblocking Titania-like on-demand V2 for baud selector 0 (0/1)")
set(MODBUS_AUTOBAUD_V2_REACQUIRE_ENABLE "0" CACHE STRING "M9 opt-in recovery on repeated UART FE/PE; requires V2 (0/1)")
set(MODBUS_G_TEST_HOOKS "0" CACHE STRING "Enable Milestone G software qualification hooks (0/1)")
set(PYXIS_HEALTH_ENABLE "0" CACHE STRING "VR-M1: enable independent system health supervisor and read-only diagnostics (0/1)")
set(PYXIS_HEALTH_RESET_ENABLE "0" CACHE STRING "VR-M1: permit supervised MCU software reset after persistent runtime fault (0/1)")
set(MODBUS_PYXIS_DMA_ABSOLUTE "0" CACHE STRING "Pyxis absolute-position DMA transport (0=baseline, 1=next milestone)")
set(MODBUS_PYXIS_HW_RTO "0" CACHE STRING "Pyxis USART receiver-timeout framing (0=off, 1=on)")
set(MODBUS_PYXIS_TX_IT "1" CACHE STRING "Pyxis interrupt-driven TX (0=blocking, 1=IT)")
set(MODBUS_PYXIS_HW_DE "0" CACHE STRING "Pyxis RS485 DE control (0=software, 1=USART hardware)")

# Core project settings
project(${CMAKE_PROJECT_NAME} LANGUAGES C ASM)
# GNU Arm versions supplied by STM32CubeIDE and Linux runners differ.
# Keep cyclomatic complexity output on toolchains that support the option,
# but allow older compilers to build the identical firmware sources.
include(CheckCCompilerFlag)
check_c_compiler_flag("-fcyclomatic-complexity" PYXIS_CC_HAS_CYCLOMATIC_COMPLEXITY)
message("Build type: " ${CMAKE_BUILD_TYPE})

# Resolve auxiliary GNU Arm tools beside the compiler.  This keeps BIN/HEX
# generation working in IDE builds where arm-none-eabi-gcc is configured by
# full path but the toolchain directory is not present on PATH.
if (CMAKE_C_COMPILER)
    get_filename_component(_GNU_ARM_BIN_DIR "${CMAKE_C_COMPILER}" DIRECTORY)
    if (WIN32)
        set(_GNU_ARM_OBJCOPY "${_GNU_ARM_BIN_DIR}/arm-none-eabi-objcopy.exe")
        set(_GNU_ARM_SIZE "${_GNU_ARM_BIN_DIR}/arm-none-eabi-size.exe")
    else()
        set(_GNU_ARM_OBJCOPY "${_GNU_ARM_BIN_DIR}/arm-none-eabi-objcopy")
        set(_GNU_ARM_SIZE "${_GNU_ARM_BIN_DIR}/arm-none-eabi-size")
    endif()
    if (EXISTS "${_GNU_ARM_OBJCOPY}")
        set(CMAKE_OBJCOPY "${_GNU_ARM_OBJCOPY}" CACHE FILEPATH "GNU Arm objcopy" FORCE)
        set(CMAKE_OBJCOPY "${_GNU_ARM_OBJCOPY}")
    endif()
    if (EXISTS "${_GNU_ARM_SIZE}")
        set(CMAKE_SIZE "${_GNU_ARM_SIZE}" CACHE FILEPATH "GNU Arm size" FORCE)
        set(CMAKE_SIZE "${_GNU_ARM_SIZE}")
    endif()
endif()

# Enable CMake support for ASM and C languages
enable_language(C ASM)

# Create an executable object type
add_executable(${CMAKE_PROJECT_NAME})

# Add STM32CubeMX generated sources
add_subdirectory(cmake/stm32cubemx)

# Link directories setup
target_link_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined library search paths
)

# Add sources to executable
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    # Application core
    ${CMAKE_CURRENT_SOURCE_DIR}/App/Application/Tasks/task_vibration.c
    ${CMAKE_CURRENT_SOURCE_DIR}/App/Application/Tasks/task_modbus.c
    ${CMAKE_CURRENT_SOURCE_DIR}/App/Application/Ports/sensor_bus_port.c
    ${CMAKE_CURRENT_SOURCE_DIR}/App/Application/Services/Vibration/vibration_algorithm.c
    ${CMAKE_CURRENT_SOURCE_DIR}/App/Application/Services/Vibration/bearing_freq_calculation.c
    ${CMAKE_CURRENT_SOURCE_DIR}/App/Application/Modules/Modbus/modbus_module.c
    ${CMAKE_CURRENT_SOURCE_DIR}/App/Application/Modules/Vibration/vibration_module.c

    # Hardware-specific implementations
    ${CMAKE_CURRENT_SOURCE_DIR}/App/BSP/Storage/storage_kv.c
    ${CMAKE_CURRENT_SOURCE_DIR}/App/BSP/Storage/sys_storage_partition.c
    ${CMAKE_CURRENT_SOURCE_DIR}/App/BSP/Sensors/IIS3DWB/iis3dwb_sensor.c

    # Product-specific mappings
    ${CMAKE_CURRENT_SOURCE_DIR}/App/Product/RegisterMap/Modbus/modbus_app_adapter.c
    ${CMAKE_CURRENT_SOURCE_DIR}/App/Product/RegisterMap/Modbus/vibration_modbus_adapter.c
    ${CMAKE_CURRENT_SOURCE_DIR}/App/Product/Validation/system_validator.c
    # External sensor drivers
    ${CMAKE_CURRENT_SOURCE_DIR}/Drivers/IIS3DWB/iis3dwb_reg.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/app_led.c
    # ${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/main.c
    # FreeModbus middleware
    ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/FreeModbus/modbus/mb.c
    ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/FreeModbus/modbus/functions/mbfunccoils.c
    ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/FreeModbus/modbus/functions/mbfuncdiag.c
    ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/FreeModbus/modbus/functions/mbfuncdisc.c
    ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/FreeModbus/modbus/functions/mbfuncholding.c
    ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/FreeModbus/modbus/functions/mbfuncinput.c
    ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/FreeModbus/modbus/functions/mbfuncother.c
    ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/FreeModbus/modbus/functions/mbutils.c
    ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/FreeModbus/modbus/rtu/mbrtu.c
    ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/FreeModbus/modbus/rtu/mbcrc.c
    ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/FreeModbus/port/user_mb_app.c
    ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/FreeModbus/port/cmsis_rtos2/portcritical.c
    ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/FreeModbus/port/cmsis_rtos2/portevent.c
    ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/FreeModbus/port/cmsis_rtos2/portserial.c
    ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/FreeModbus/port/cmsis_rtos2/porttimer.c

    # EEPROM emulation middleware
    ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/EEPROM_Emul/Core/eeprom_emul.c
    ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/EEPROM_Emul/Porting/STM32H5/flash_interface.c

    # Custom Modbus protocol kernel
    ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/ModbusEngine/Src/modbus_core.c
    ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/ModbusEngine/Src/modbus_crc.c
    ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/ModbusEngine/Src/modbus_port_engine.c
    ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/ModbusEngine/Src/modbus_engine_port.c
    ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/ModbusEngine/Src/modbus_engine_runtime.c
    ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/ModbusEngine/Src/modbus_persistence.c
    ${CMAKE_CURRENT_SOURCE_DIR}/App/Product/RegisterMap/Modbus/modbus_map.c
    ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/ModbusEngine/Src/modbus_engine_map.c
    ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/ModbusEngine/Src/modbus_engine_tx.c
    ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/ModbusEngine/Src/modbus_autobaud_capture.c
    ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/ModbusEngine/Src/modbus_autobaud_score.c
    ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/ModbusEngine/Src/modbus_autobaud_validate.c
    ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/ModbusEngine/Src/modbus_autobaud_scan.c
    ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/ModbusEngine/Src/modbus_autobaud_startup.c
    ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/ModbusEngine/Src/modbus_autobaud_diag.c
)

# M4 opt-in: compile and check physical transaction adapter while keeping
# the on-demand supervisor disconnected from the active Modbus task.
# DO NOT force this flag on in presets or production builds.
if(MODBUS_AUTOBAUD_V2_PORT_ENABLE STREQUAL "1")
    if(NOT MODBUS_ENGINE_ACTIVE STREQUAL "1")
        message(FATAL_ERROR "V2 UART transaction port requires the custom Modbus engine")
    endif()
    if(MODBUS_AUTOBAUD_ENABLE STREQUAL "1")
        message(FATAL_ERROR "V2 UART transaction port and legacy autobaud cannot be enabled together")
    endif()
    target_sources(${CMAKE_PROJECT_NAME} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/AutobaudV2/Src/autobaud_v2.c
        ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/AutobaudV2/Src/autobaud_uart_transaction.c
        ${CMAKE_CURRENT_SOURCE_DIR}/App/BSP/Communication/pyxis_autobaud_uart_stm32h563.c
    )
    target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
        ${CMAKE_SOURCE_DIR}/App/Middleware/AutobaudV2/Inc
        ${CMAKE_SOURCE_DIR}/App/BSP/Communication
    )
endif()

# M5 opt-in: compile interrupt-driven TIM2_CH4 capture and reusable scorer.
# No on-demand coordinator/task wiring is enabled by these build switches.
if(MODBUS_AUTOBAUD_V2_CAPTURE_ENABLE STREQUAL "1")
    if(NOT MODBUS_AUTOBAUD_V2_PORT_ENABLE STREQUAL "1")
        message(FATAL_ERROR "M5 TIM2 capture requires M4 UART port enabled")
    endif()
    target_sources(${CMAKE_PROJECT_NAME} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/AutobaudV2/Src/autobaud_edge_stream.c
        ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/AutobaudV2/Src/autobaud_score.c
        ${CMAKE_CURRENT_SOURCE_DIR}/App/BSP/Communication/pyxis_autobaud_capture_stm32h563.c
    )
endif()

# M6 opt-in: passive RTU evidence and first-request observation.
# Detection frames are NEVER sent to the normal Modbus responder.
if(MODBUS_AUTOBAUD_V2_FRAMING_ENABLE STREQUAL "1")
    if(NOT MODBUS_AUTOBAUD_V2_CAPTURE_ENABLE STREQUAL "1")
        message(FATAL_ERROR "M6 passive framing requires M5 capture enabled")
    endif()
    target_sources(${CMAKE_PROJECT_NAME} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/AutobaudV2/Src/autobaud_activity.c
        ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/AutobaudV2/Src/autobaud_initial_window.c
        ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/AutobaudV2/Src/autobaud_validate.c
        ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/AutobaudV2/Src/autobaud_v2_evidence.c
        ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/AutobaudV2/Src/autobaud_rtu_assembly.c
        ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/AutobaudV2/Src/autobaud_v2_candidate.c
        ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/AutobaudV2/Src/autobaud_v2_framing.c
        ${CMAKE_CURRENT_SOURCE_DIR}/App/BSP/Communication/pyxis_autobaud_framing_stm32h563.c
    )
endif()

# M7 opt-in: connect the cooperative M3 supervisor to M4-M6 from the
# existing FreeRTOS Modbus task. No legacy scanner or startup wait.
if(MODBUS_AUTOBAUD_V2_ENABLE STREQUAL "1")
    if(NOT MODBUS_AUTOBAUD_V2_FRAMING_ENABLE STREQUAL "1")
        message(FATAL_ERROR "M7 V2 coordinator requires M4-M6 enabled")
    endif()
    if(NOT MODBUS_ENGINE_ACTIVE STREQUAL "1" OR
       NOT MODBUS_AUTOBAUD_ENABLE STREQUAL "0" OR
       NOT MODBUS_ENGINE_FORCE_FIXED_COMM STREQUAL "0")
        message(FATAL_ERROR "M7 requires custom Modbus, no legacy autobaud and no force-fixed mode")
    endif()
    target_sources(${CMAKE_PROJECT_NAME} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/AutobaudV2/Src/autobaud_ondemand.c
        ${CMAKE_CURRENT_SOURCE_DIR}/App/BSP/Communication/pyxis_autobaud_v2_stm32h563.c
    )
endif()

# M9 opt-in post-lock reacquisition. Never enabled in presets/default builds.
if(MODBUS_AUTOBAUD_V2_REACQUIRE_ENABLE STREQUAL "1")
    if(NOT MODBUS_AUTOBAUD_V2_ENABLE STREQUAL "1")
        message(FATAL_ERROR "M9 reacquisition requires full V2 on-demand enabled")
    endif()
    target_sources(${CMAKE_PROJECT_NAME} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/App/Middleware/AutobaudV2/Src/autobaud_reacquire.c
    )
endif()

# VR-M1: opt-in only; the nonblocking V2 Modbus owner avoids treating intentional
# legacy startup autobaud waits as stalled tasks.
if(NOT PYXIS_HEALTH_ENABLE MATCHES "^[01]$" OR NOT PYXIS_HEALTH_RESET_ENABLE MATCHES "^[01]$")
    message(FATAL_ERROR "Pyxis health switches must be 0 or 1")
endif()
if(PYXIS_HEALTH_RESET_ENABLE STREQUAL "1" AND NOT PYXIS_HEALTH_ENABLE STREQUAL "1")
    message(FATAL_ERROR "Supervised reset requires the health supervisor")
endif()
if(PYXIS_HEALTH_ENABLE STREQUAL "1")
    if(NOT MODBUS_ENGINE_ACTIVE STREQUAL "1" OR NOT MODBUS_AUTOBAUD_V2_ENABLE STREQUAL "1")
        message(FATAL_ERROR "VR-M1 qualification requires the custom Modbus V2 runtime")
    endif()
    target_sources(${CMAKE_PROJECT_NAME} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/App/Application/Tasks/system_health.c
    )
endif()

# Add include paths
target_include_directories(${PROJECT_NAME} PRIVATE
    # Core & HAL
    ${CMAKE_SOURCE_DIR}/Core/Inc
    ${CMAKE_SOURCE_DIR}/Drivers/STM32H5xx_HAL_Driver/Inc
    ${CMAKE_SOURCE_DIR}/Drivers/STM32H5xx_HAL_Driver/Inc/Legacy
    ${CMAKE_SOURCE_DIR}/Drivers/CMSIS/Device/ST/STM32H5xx/Include
    ${CMAKE_SOURCE_DIR}/Drivers/CMSIS/Include
    
    # CMSIS DSP & Third Party
    ${CMAKE_SOURCE_DIR}/Middlewares/Third_Party/ARM_CMSIS/PrivateInclude
    ${CMAKE_SOURCE_DIR}/Middlewares/Third_Party/ARM_CMSIS/Include
     ${CMAKE_SOURCE_DIR}/Middlewares/Third_Party/ARM_CMSIS/Include/dsp
    ${CMAKE_SOURCE_DIR}/Middlewares/Third_Party/ARM_CMSIS/Source/CommonTables
    ${CMAKE_SOURCE_DIR}/Middlewares/Third_Party/ARM_CMSIS/Source/TransformFunctions
    
    # Custom DSP components
    ${CMAKE_SOURCE_DIR}/App/Libraries/DSP/CommonTables
    ${CMAKE_SOURCE_DIR}/App/Libraries/DSP/ComplexMathFunctions
    ${CMAKE_SOURCE_DIR}/App/Libraries/DSP/TransformFunctions
    ${CMAKE_SOURCE_DIR}/App/Libraries/DSP/StatisticsFunctions
    ${CMAKE_SOURCE_DIR}/App/Libraries/DSP/BasicMathFunctions
    
    # FreeRTOS
    ${CMAKE_SOURCE_DIR}/Middlewares/Third_Party/FreeRTOS/Source/include
    ${CMAKE_SOURCE_DIR}/Middlewares/Third_Party/FreeRTOS/Source/portable/GCC/ARM_CM33_NTZ/non_secure
    ${CMAKE_SOURCE_DIR}/Middlewares/Third_Party/FreeRTOS/Source/CMSIS_RTOS_V2
    ${CMAKE_SOURCE_DIR}/Middlewares/Third_Party/CMSIS/RTOS2/Include
    
    # Application code
    ${CMAKE_SOURCE_DIR}/App/Application/Tasks
    ${CMAKE_SOURCE_DIR}/App/Application/Modules/Modbus
    ${CMAKE_SOURCE_DIR}/App/Application/Modules/Vibration
    ${CMAKE_SOURCE_DIR}/App/Application/Ports
    ${CMAKE_SOURCE_DIR}/App/Application/Services/Vibration
    ${CMAKE_SOURCE_DIR}/App/BSP/Sensors/IIS3DWB
    ${CMAKE_SOURCE_DIR}/App/BSP/Storage
    ${CMAKE_SOURCE_DIR}/App/Product/Configurations
    ${CMAKE_SOURCE_DIR}/App/Product/Validation
    ${CMAKE_SOURCE_DIR}/App/Product/RegisterMap/Modbus
   
    ${CMAKE_SOURCE_DIR}/App/Middleware/ModbusEngine/Inc

    # FreeModbus middleware
    ${CMAKE_SOURCE_DIR}/App/Middleware/FreeModbus
    ${CMAKE_SOURCE_DIR}/App/Middleware/FreeModbus/port
    ${CMAKE_SOURCE_DIR}/App/Middleware/FreeModbus/port/cmsis_rtos2
    ${CMAKE_SOURCE_DIR}/App/Middleware/FreeModbus/modbus
    ${CMAKE_SOURCE_DIR}/App/Middleware/FreeModbus/modbus/include
    ${CMAKE_SOURCE_DIR}/App/Middleware/FreeModbus/modbus/functions
    ${CMAKE_SOURCE_DIR}/App/Middleware/FreeModbus/modbus/ascii
    ${CMAKE_SOURCE_DIR}/App/Middleware/FreeModbus/modbus/rtu
    ${CMAKE_SOURCE_DIR}/App/Middleware/FreeModbus/modbus/tcp

    # Drivers
    ${CMAKE_SOURCE_DIR}/Drivers/IIS3DWB
    ${CMAKE_SOURCE_DIR}/Drivers/Flash_Storage
    
    # EEPROM Emulation
    ${CMAKE_SOURCE_DIR}/App/Middleware/EEPROM_Emul/Core
    ${CMAKE_SOURCE_DIR}/App/Middleware/EEPROM_Emul/Porting
    ${CMAKE_SOURCE_DIR}/App/Middleware/EEPROM_Emul/Porting/STM32H5
)
# Add project symbols (macros)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
   DEBUG
    EEPROM_MAX_VIRTUAL_ID=1000
    FEATURE_STORAGE_USE_RTOS=1
    FLASH_LINES_128B=1
    USE_HAL_DRIVER
    STM32H563xx
    MODBUS_ENGINE_ACTIVE=${MODBUS_ENGINE_ACTIVE}
    MODBUS_ENGINE_FORCE_FIXED_COMM=${MODBUS_ENGINE_FORCE_FIXED_COMM}
    MODBUS_AUTOBAUD_ENABLE=${MODBUS_AUTOBAUD_ENABLE}
    MODBUS_AUTOBAUD_V2_PORT_ENABLE=${MODBUS_AUTOBAUD_V2_PORT_ENABLE}
    MODBUS_AUTOBAUD_V2_CAPTURE_ENABLE=${MODBUS_AUTOBAUD_V2_CAPTURE_ENABLE}
    MODBUS_AUTOBAUD_V2_FRAMING_ENABLE=${MODBUS_AUTOBAUD_V2_FRAMING_ENABLE}
    MODBUS_AUTOBAUD_V2_ENABLE=${MODBUS_AUTOBAUD_V2_ENABLE}
    MODBUS_AUTOBAUD_V2_REACQUIRE_ENABLE=${MODBUS_AUTOBAUD_V2_REACQUIRE_ENABLE}
    MODBUS_G_TEST_HOOKS=${MODBUS_G_TEST_HOOKS}
    PYXIS_HEALTH_ENABLE=${PYXIS_HEALTH_ENABLE}
    PYXIS_HEALTH_RESET_ENABLE=${PYXIS_HEALTH_RESET_ENABLE}
    MODBUS_PYXIS_DMA_ABSOLUTE=${MODBUS_PYXIS_DMA_ABSOLUTE}
    MODBUS_PYXIS_HW_RTO=${MODBUS_PYXIS_HW_RTO}
    MODBUS_PYXIS_TX_IT=${MODBUS_PYXIS_TX_IT}
    MODBUS_PYXIS_HW_DE=${MODBUS_PYXIS_HW_DE}
)

# Remove wrong libob.a library dependency when using cpp files
list(REMOVE_ITEM CMAKE_C_IMPLICIT_LINK_LIBRARIES ob)

# Add linked libraries
target_link_libraries(${CMAKE_PROJECT_NAME}
    stm32cubemx

    # Add user defined libraries
)

target_compile_options(${PROJECT_NAME} PRIVATE
    -mcpu=cortex-m33
    -mthumb
    -mfpu=fpv5-sp-d16
    -mfloat-abi=hard
    -std=gnu11
    -g3
    -O0
    -Wall
    -ffunction-sections
    -fdata-sections
    -fstack-usage
    $<$<BOOL:${PYXIS_CC_HAS_CYCLOMATIC_COMPLEXITY}>:-fcyclomatic-complexity>
)

# Linker specs and core flags are already provided by STM32Cube/toolchain settings.
# Avoid re-adding nano.specs here, which causes duplicate spec registration on GCC 14.

# Generate additional firmware images next to the .elf (e.g. .bin for flashing tools).
add_custom_command(TARGET ${CMAKE_PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O ihex
        $<TARGET_FILE:${CMAKE_PROJECT_NAME}>
        $<TARGET_FILE_DIR:${CMAKE_PROJECT_NAME}>/$<TARGET_FILE_BASE_NAME:${CMAKE_PROJECT_NAME}>.hex
    COMMAND ${CMAKE_OBJCOPY} -O binary
        $<TARGET_FILE:${CMAKE_PROJECT_NAME}>
        $<TARGET_FILE_DIR:${CMAKE_PROJECT_NAME}>/$<TARGET_FILE_BASE_NAME:${CMAKE_PROJECT_NAME}>.bin
    COMMAND ${CMAKE_SIZE} --format=berkeley $<TARGET_FILE:${CMAKE_PROJECT_NAME}>
    VERBATIM
)
