# =============================================================================
#  Parcial Taller 5 - NUCLEO-F411RE
#  Autor: Emanuel Llanos Diaz <ellanos@unal.edu.co>
# =============================================================================
cmake_minimum_required(VERSION 3.20)

set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)
set(CMAKE_C_COMPILER_FORCED TRUE)
set(CMAKE_CXX_COMPILER_FORCED TRUE)

include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/target.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/gcc-arm-none-eabi.cmake)

project(Examen)

# Paquete de firmware de ST (CMSIS + HAL). Se usa desde su carpeta, sin copiarlo.
set(CMSIS_ROOT "/home/emanu/TallerV/STM32Cube/Repository/STM32Cube_FW_F4_V1.28.0")
set(HAL_DIR    "${CMSIS_ROOT}/Drivers/STM32F4xx_HAL_Driver")

enable_language(C ASM)

set(PROJECT_NAME Examen)

add_executable(${PROJECT_NAME})

# Archivos que maneja la extension de ST (main.c esta listado en files.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/flags.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/components.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/files.cmake)

# ---- Drivers HAL ------------------------------------------------------------
# Cada .c necesita su #define HAL_xxx_MODULE_ENABLED en
# Core/Inc/stm32f4xx_hal_conf.h. Si falta uno de los dos, el enlazador
# reporta "undefined reference".
set(HAL_SOURCES
  ${HAL_DIR}/Src/stm32f4xx_hal.c
  ${HAL_DIR}/Src/stm32f4xx_hal_cortex.c
  ${HAL_DIR}/Src/stm32f4xx_hal_rcc.c
  ${HAL_DIR}/Src/stm32f4xx_hal_rcc_ex.c
  ${HAL_DIR}/Src/stm32f4xx_hal_pwr.c
  ${HAL_DIR}/Src/stm32f4xx_hal_pwr_ex.c
  ${HAL_DIR}/Src/stm32f4xx_hal_flash.c
  ${HAL_DIR}/Src/stm32f4xx_hal_flash_ex.c
  ${HAL_DIR}/Src/stm32f4xx_hal_gpio.c
  ${HAL_DIR}/Src/stm32f4xx_hal_dma.c
  ${HAL_DIR}/Src/stm32f4xx_hal_dma_ex.c
  ${HAL_DIR}/Src/stm32f4xx_hal_tim.c
  ${HAL_DIR}/Src/stm32f4xx_hal_tim_ex.c
  ${HAL_DIR}/Src/stm32f4xx_hal_uart.c
  ${HAL_DIR}/Src/stm32f4xx_hal_i2c.c
)

target_sources(${PROJECT_NAME} PRIVATE
  ${CMSIS_ROOT}/Drivers/CMSIS/Device/ST/STM32F4xx/Source/Templates/system_stm32f4xx.c
  ${HAL_SOURCES}
)

target_include_directories(${PROJECT_NAME} PRIVATE
  ${CMAKE_SOURCE_DIR}/Core/Inc
  ${CMSIS_ROOT}/Drivers/CMSIS/Core/Include
  ${CMSIS_ROOT}/Drivers/CMSIS/Device/ST/STM32F4xx/Include
  ${HAL_DIR}/Inc
)

target_compile_definitions(${PROJECT_NAME} PRIVATE
  STM32F411xE
  USE_HAL_DRIVER
)

# ---- Modulos del proyecto ---------------------------------------------------
target_sources(${PROJECT_NAME} PRIVATE
  ${CMAKE_SOURCE_DIR}/Core/Src/stm32f4xx_it.c
  ${CMAKE_SOURCE_DIR}/Core/Src/system.c
  ${CMAKE_SOURCE_DIR}/Core/Src/heartbeat.c
  ${CMAKE_SOURCE_DIR}/Core/Src/console.c
  ${CMAKE_SOURCE_DIR}/Core/Src/mco.c
  ${CMAKE_SOURCE_DIR}/Core/Src/cmd_parser.c
  ${CMAKE_SOURCE_DIR}/Core/Src/commands.c
  ${CMAKE_SOURCE_DIR}/Core/Src/i2c_bus.c
  ${CMAKE_SOURCE_DIR}/Core/Src/ds1307.c
  ${CMAKE_SOURCE_DIR}/Core/Src/mpu6050.c
  ${CMAKE_SOURCE_DIR}/Core/Src/inputs.c
  ${CMAKE_SOURCE_DIR}/Core/Src/capture.c
  ${CMAKE_SOURCE_DIR}/Core/Src/servo.c
  ${CMAKE_SOURCE_DIR}/Core/Src/ssd1306.c
  ${CMAKE_SOURCE_DIR}/Core/Src/screen.c
  ${CMAKE_SOURCE_DIR}/Core/Src/game.c
  ${CMAKE_SOURCE_DIR}/Core/Src/app.c
)
