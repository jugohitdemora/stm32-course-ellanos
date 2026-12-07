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

#include <stdint.h>

/* Configura PB5 (pin INT del MPU-6050) como interrupcion externa */
void inputs_Init(void);

/* Cuantos pulsos ha dado el pin INT desde el arranque. El MPU-6050 da un
 * pulso por cada muestra nueva: 1000 por segundo. */
uint32_t inputs_GetSampleCount(void);

#endif /* _INPUTS_H_ */
