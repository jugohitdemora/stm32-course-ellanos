/**
 ******************************************************************************
 * @file    i2c_bus.h
 * @author  Emanuel Llanos Diaz <ellanos@unal.edu.co>
 * @brief   Los dos buses I2C del montaje y sus operaciones basicas.
 *          Parcial Taller 5 - NUCLEO-F411RE
 ******************************************************************************
 */
#ifndef _I2C_BUS_H_
#define _I2C_BUS_H_

#include <stdbool.h>
#include <stdint.h>

/* I2C_BUS_1: I2C1 a 100 kHz, PB8 (SCL) y PB7 (SDA). RTC DS1307 y OLED.
 * I2C_BUS_2: I2C2 a 400 kHz, PB10 (SCL) y PB9 (SDA). MPU-6050 solo. */
typedef enum
{
	I2C_BUS_1 = 0,
	I2C_BUS_2 = 1
} i2c_bus_t;

#define I2C_BUS_COUNT   2U

/* Configura los pines y el periferico. internal_pullups activa las
 * resistencias internas del MCU, para cuando no hay externas. */
bool i2c_bus_Init(i2c_bus_t bus, bool internal_pullups);

/* Escribe length bytes a partir del registro reg del esclavo address */
bool i2c_bus_Write(i2c_bus_t bus, uint8_t address, uint8_t reg, const uint8_t *data, uint16_t length);

/* Lee length bytes a partir del registro reg del esclavo address */
bool i2c_bus_Read(i2c_bus_t bus, uint8_t address, uint8_t reg, uint8_t *data, uint16_t length);

/* Codigo de error de la HAL en la ultima operacion (0 = sin error).
 * Bits: 0x01 bus, 0x02 arbitraje perdido, 0x04 sin ACK, 0x20 tiempo agotado */
uint32_t i2c_bus_GetLastError(i2c_bus_t bus);

#endif /* _I2C_BUS_H_ */
