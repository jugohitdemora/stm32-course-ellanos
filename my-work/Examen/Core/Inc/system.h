/**
 ******************************************************************************
 * @file    system.h
 * @author  Emanuel Llanos Diaz <ellanos@unal.edu.co>
 * @brief   Reloj del sistema, reloj de los timers y manejo de errores.
 *          Parcial Taller 5 - NUCLEO-F411RE
 ******************************************************************************
 */
#ifndef _SYSTEM_H_
#define _SYSTEM_H_

#include <stdbool.h>
#include <stdint.h>

/* Lleva el procesador a 100 MHz con el PLL alimentado por el HSI */
void system_ClockConfig(void);

/* Frecuencia que reciben los timers de APB1 (TIM2 a TIM5), en Hz */
uint32_t system_GetApb1TimerClock(void);

/* Asercion: si la condicion es falsa, detiene el programa en el manejador
 * de errores. Revisa lo que nunca deberia ocurrir. */
void system_Assert(bool condition);

/* Apaga las interrupciones y detiene el programa. Solo para fallas graves */
void system_ErrorHandler(void);

#endif /* _SYSTEM_H_ */
