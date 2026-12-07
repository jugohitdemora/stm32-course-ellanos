/**
 ******************************************************************************
 * @file    ds1307.c
 * @author  Emanuel Llanos Diaz <ellanos@unal.edu.co>
 * @brief   Reloj de tiempo real DS1307 (modulo Tiny RTC), en el bus I2C 1.
 *          Parcial Taller 5 - NUCLEO-F411RE
 ******************************************************************************
 *
 *  Registros del DS1307 (todos en BCD: 0x59 significa cincuenta y nueve):
 *
 *      0x00  segundos   bit 7 = CH (Clock Halt): en 1 el oscilador esta
 *                       detenido. Un DS1307 nuevo o sin pila arranca asi.
 *      0x01  minutos
 *      0x02  horas      bit 6 = 0 -> formato de 24 horas
 *      0x03  dia de la semana (1 a 7)
 *      0x04  dia del mes
 *      0x05  mes
 *      0x06  ano (00 a 99)
 *
 *      0x08 a 0x3F  56 bytes de RAM de uso libre. Los mantiene la pila.
 *
 *  BCD: cada digito decimal ocupa 4 bits.
 *      23 decimal -> 0x23 = 0010 0011
 ******************************************************************************
 */
#include "ds1307.h"
#include "i2c_bus.h"

#define DS1307_BUS            I2C_BUS_1
#define DS1307_REG_SECONDS    0x00U
#define DS1307_TIME_BYTES     7U
#define DS1307_CH_BIT         0x80U    /* Clock Halt, en el registro de segundos */
#define DS1307_SECONDS_MASK   0x7FU
#define DS1307_HOURS_MASK     0x3FU    /* horas en formato de 24 horas */
#define DS1307_REG_RAM        0x08U    /* primer byte de la RAM libre */

static uint8_t ds1307_BcdToBin(uint8_t bcd);
static uint8_t ds1307_BinToBcd(uint8_t bin);

bool ds1307_Start(bool *was_halted)
{
	uint8_t seconds = 0U;

	if (!i2c_bus_Read(DS1307_BUS, DS1307_ADDRESS, DS1307_REG_SECONDS, &seconds, 1U))
	{
		return false;
	}
	*was_halted = (seconds & DS1307_CH_BIT) != 0U;
	if (*was_halted)
	{
		/* Se reescriben los mismos segundos con el bit CH en 0 */
		seconds &= DS1307_SECONDS_MASK;
		return i2c_bus_Write(DS1307_BUS, DS1307_ADDRESS, DS1307_REG_SECONDS, &seconds, 1U);
	}
	return true;
}

bool ds1307_GetTime(ds1307_time_t *time)
{
	uint8_t raw[DS1307_TIME_BYTES] = {0};

	/* Los 7 registros se leen de una sola vez para que sean coherentes */
	if (!i2c_bus_Read(DS1307_BUS, DS1307_ADDRESS, DS1307_REG_SECONDS, raw, DS1307_TIME_BYTES))
	{
		return false;
	}
	time->seconds = ds1307_BcdToBin(raw[0] & DS1307_SECONDS_MASK);
	time->minutes = ds1307_BcdToBin(raw[1]);
	time->hours   = ds1307_BcdToBin(raw[2] & DS1307_HOURS_MASK);
	time->weekday = ds1307_BcdToBin(raw[3]);
	time->day     = ds1307_BcdToBin(raw[4]);
	time->month   = ds1307_BcdToBin(raw[5]);
	time->year    = ds1307_BcdToBin(raw[6]);
	return true;
}

bool ds1307_SetTime(const ds1307_time_t *time)
{
	uint8_t raw[DS1307_TIME_BYTES];

	/* Segundos con CH = 0 y horas con el bit 6 = 0 (formato de 24 horas) */
	raw[0] = ds1307_BinToBcd(time->seconds) & DS1307_SECONDS_MASK;
	raw[1] = ds1307_BinToBcd(time->minutes);
	raw[2] = ds1307_BinToBcd(time->hours) & DS1307_HOURS_MASK;
	raw[3] = ds1307_BinToBcd(time->weekday);
	raw[4] = ds1307_BinToBcd(time->day);
	raw[5] = ds1307_BinToBcd(time->month);
	raw[6] = ds1307_BinToBcd(time->year);
	return i2c_bus_Write(DS1307_BUS, DS1307_ADDRESS, DS1307_REG_SECONDS, raw, DS1307_TIME_BYTES);
}

bool ds1307_ReadRam(uint8_t offset, uint8_t *data, uint8_t length)
{
	if (((uint16_t)offset + length) > DS1307_RAM_BYTES)
	{
		return false;
	}
	return i2c_bus_Read(DS1307_BUS, DS1307_ADDRESS, (uint8_t)(DS1307_REG_RAM + offset), data, length);
}

bool ds1307_WriteRam(uint8_t offset, const uint8_t *data, uint8_t length)
{
	if (((uint16_t)offset + length) > DS1307_RAM_BYTES)
	{
		return false;
	}
	return i2c_bus_Write(DS1307_BUS, DS1307_ADDRESS, (uint8_t)(DS1307_REG_RAM + offset), data, length);
}

/* 0x59 -> 5 x 10 + 9 = 59 */
static uint8_t ds1307_BcdToBin(uint8_t bcd)
{
	return (uint8_t)(((bcd >> 4) * 10U) + (bcd & 0x0FU));
}

/* 59 -> (5 << 4) | 9 = 0x59 */
static uint8_t ds1307_BinToBcd(uint8_t bin)
{
	return (uint8_t)(((bin / 10U) << 4) | (bin % 10U));
}
