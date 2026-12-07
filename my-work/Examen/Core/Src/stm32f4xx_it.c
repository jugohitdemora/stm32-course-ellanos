/**
 ******************************************************************************
 * @file    stm32f4xx_it.c
 * @author  Emanuel Llanos Diaz <ellanos@unal.edu.co>
 * @brief   Excepciones del nucleo. Las interrupciones de perifericos (TIM2,
 *          EXTI) viven en el modulo dueno de cada periferico.
 *          Parcial Taller 5 - NUCLEO-F411RE
 ******************************************************************************
 */
#include "stm32f4xx_hal.h"

void SysTick_Handler(void);

/* Base de tiempo de la HAL: HAL_GetTick(), HAL_Delay() y los timeouts */
void SysTick_Handler(void)
{
	HAL_IncTick();
}
