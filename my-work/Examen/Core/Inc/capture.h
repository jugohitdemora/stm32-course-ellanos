/**
 ******************************************************************************
 * @file    capture.h
 * @author  Emanuel Llanos Diaz <ellanos@unal.edu.co>
 * @brief   Captura por rafaga del acelerometro: 512 muestras a 1 kHz.
 *          Parcial Taller 5 - NUCLEO-F411RE
 ******************************************************************************
 */
#ifndef _CAPTURE_H_
#define _CAPTURE_H_

#include <stdbool.h>
#include <stdint.h>
#include "mpu6050.h"

#define CAPTURE_SAMPLES   512U

/* Resultado de la ultima rafaga */
typedef struct
{
	bool     valid;         /* true: los arreglos tienen 512 muestras     */
	uint32_t duration_ms;   /* tiempo entre la primera y la ultima        */
	uint32_t missed;        /* pulsos del sensor que no alcanzaron a leerse */
} capture_info_t;

/* Inicia el bus I2C 2 y el MPU-6050. Antes hay que llamar inputs_Init() */
bool capture_Init(void);

/* Toma 512 muestras seguidas, una por cada pulso del sensor. No vuelve
 * hasta terminar (cerca de 0.5 s). Devuelve false si el sensor falla. */
bool capture_Run(void);

/* Lee una sola muestra, la mas reciente. Para mostrarla en pantalla */
bool capture_ReadNow(mpu6050_accel_t *sample);

/* Datos de la ultima rafaga */
void capture_GetInfo(capture_info_t *info);

/* Muestra numero index (0 a 511) de la ultima rafaga, en cuentas crudas */
void capture_GetSample(uint16_t index, mpu6050_accel_t *sample);

/* Pasa cuentas crudas a milesimas de g (1 g = 1000 mg) */
int32_t capture_ToMilliG(int32_t counts);

#endif /* _CAPTURE_H_ */
