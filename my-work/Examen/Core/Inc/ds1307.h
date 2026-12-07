/**
 ******************************************************************************
 * @file    ds1307.h
 * @author  Emanuel Llanos Diaz <ellanos@unal.edu.co>
 * @brief   Reloj de tiempo real DS1307 (modulo Tiny RTC), en el bus I2C 1.
 *          Parcial Taller 5 - NUCLEO-F411RE
 ******************************************************************************
 */
#ifndef _DS1307_H_
#define _DS1307_H_

#include <stdbool.h>
#include <stdint.h>

#define DS1307_ADDRESS     0x68U
#define DS1307_RAM_BYTES   56U     /* RAM libre que conserva la pila */

/* Fecha y hora en binario normal (no BCD), hora en formato de 24 horas */
typedef struct
{
	uint8_t seconds;    /* 0 a 59 */
	uint8_t minutes;    /* 0 a 59 */
	uint8_t hours;      /* 0 a 23 */
	uint8_t weekday;    /* 1 a 7  */
	uint8_t day;        /* 1 a 31 */
	uint8_t month;      /* 1 a 12 */
	uint8_t year;       /* 0 a 99, anos desde 2000 */
} ds1307_time_t;

/* Enciende el oscilador si estaba detenido. *was_halted dice si lo estaba */
bool ds1307_Start(bool *was_halted);

/* Lee fecha y hora */
bool ds1307_GetTime(ds1307_time_t *time);

/* Escribe fecha y hora, y deja el oscilador encendido */
bool ds1307_SetTime(const ds1307_time_t *time);

/* Lee o escribe en la RAM libre del DS1307. offset va de 0 a 55 */
bool ds1307_ReadRam(uint8_t offset, uint8_t *data, uint8_t length);
bool ds1307_WriteRam(uint8_t offset, const uint8_t *data, uint8_t length);

#endif /* _DS1307_H_ */
