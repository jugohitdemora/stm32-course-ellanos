/**
 ******************************************************************************
 * @file    mco.h
 * @author  Emanuel Llanos Diaz <ellanos@unal.edu.co>
 * @brief   Salida MCO1 en PA8: saca un reloj interno para medirlo.
 *          Parcial Taller 5 - NUCLEO-F411RE
 ******************************************************************************
 */
#ifndef _MCO_H_
#define _MCO_H_

#include <stdbool.h>
#include <stdint.h>

#define MCO_PRESCALER_MIN   1U
#define MCO_PRESCALER_MAX   5U

/* Relojes que el examen pide mostrar por MCO1 */
typedef enum
{
	MCO_SOURCE_HSI = 0,   /* oscilador interno de 16 MHz   */
	MCO_SOURCE_LSE = 1,   /* cristal de 32.768 kHz         */
	MCO_SOURCE_PLL = 2    /* salida del PLL, 100 MHz       */
} mco_source_t;

/* Activa MCO1 con el HSI dividido entre 2 (8 MHz) */
void mco_Init(void);

/* Cambia la senal. Devuelve false si el LSE no arranca */
bool mco_SetSource(mco_source_t source);

/* Cambia el divisor, de 1 a 5. Devuelve false si esta fuera de rango */
bool mco_SetPrescaler(uint8_t prescaler);

mco_source_t mco_GetSource(void);
uint8_t mco_GetPrescaler(void);

/* Frecuencia que debe verse en PA8 con la configuracion actual, en Hz */
uint32_t mco_GetFrequencyHz(void);

/* true si la frecuencia actual obliga a usar flancos rapidos en PA8, que
 * pueden interferir con el bus I2C del acelerometro */
bool mco_DisturbsI2c(void);

#endif /* _MCO_H_ */
