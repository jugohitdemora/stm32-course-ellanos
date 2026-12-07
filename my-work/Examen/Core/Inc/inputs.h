/**
 ******************************************************************************
 * @file    inputs.h
 * @author  Emanuel Llanos Diaz <ellanos@unal.edu.co>
 * @brief   Entradas por interrupcion externa (EXTI).
 *          Parcial Taller 5 - NUCLEO-F411RE
 ******************************************************************************
 */
#ifndef _INPUTS_H_
#define _INPUTS_H_

#include <stdbool.h>
#include <stdint.h>

/* Configura PB5 (pin INT del MPU-6050) y PB6 (pulsador) como interrupciones
 * externas */
void inputs_Init(void);

/* Cuantos pulsos ha dado el pin INT desde el arranque. El MPU-6050 da un
 * pulso por cada muestra nueva: 1000 por segundo. */
uint32_t inputs_GetSampleCount(void);

/* true una sola vez por cada pulsacion del boton de modo */
bool inputs_TakeButtonPress(void);

#endif /* _INPUTS_H_ */
