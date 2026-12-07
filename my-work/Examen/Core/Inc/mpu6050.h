/**
 ******************************************************************************
 * @file    mpu6050.h
 * @author  Emanuel Llanos Diaz <ellanos@unal.edu.co>
 * @brief   Acelerometro MPU-6050 (modulo GY-521), solo en el bus I2C 2.
 *          Parcial Taller 5 - NUCLEO-F411RE
 ******************************************************************************
 */
#ifndef _MPU6050_H_
#define _MPU6050_H_

#include <stdbool.h>
#include <stdint.h>

/* Aceleracion cruda de los tres ejes, tal como sale del sensor */
typedef struct
{
	int16_t x;
	int16_t y;
	int16_t z;
} mpu6050_accel_t;

/* Con la escala de +-2 g, 1 g son 16384 cuentas */
#define MPU6050_COUNTS_PER_G   16384

/* address: 0x68 (pin AD0 en bajo, lo normal) o 0x69 (AD0 en alto) */
bool mpu6050_ReadWhoAmI(uint8_t address, uint8_t *who_am_i);

/* Despierta el sensor y lo deja muestreando a 1 kHz, con un pulso en el pin
 * INT cada vez que hay una muestra nueva */
bool mpu6050_Init(uint8_t address);

/* Lee la muestra mas reciente de los tres ejes */
bool mpu6050_ReadAccel(mpu6050_accel_t *accel);

#endif /* _MPU6050_H_ */
