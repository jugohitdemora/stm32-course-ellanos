/**
 ******************************************************************************
 * @file    inputs.c
 * @author  Emanuel Llanos Diaz <ellanos@unal.edu.co>
 * @brief   Entradas por interrupcion externa (EXTI).
 *          Parcial Taller 5 - NUCLEO-F411RE
 ******************************************************************************
 *
 *  PB5 <- pin INT del MPU-6050. El sensor da un pulso en alto de 50 us cada
 *  vez que tiene una muestra nueva, es decir, 1000 pulsos por segundo.
 *
 *      PB5 -> linea EXTI5, flanco de subida, pull-down interno.
 *
 *  Las lineas EXTI5 a EXTI9 comparten una sola rutina de interrupcion,
 *  EXTI9_5_IRQHandler. La HAL revisa que linea fue y llama a
 *  HAL_GPIO_EXTI_Callback() con el pin.
 *
 *  La rutina solo cuenta el pulso. La lectura del sensor por I2C tarda unos
 *  0.25 ms y se hace en el lazo principal, no dentro de la interrupcion.
 ******************************************************************************
 */
#include "stm32f4xx_hal.h"
#include "inputs.h"

#define INPUTS_MPU_INT_PORT   GPIOB
#define INPUTS_MPU_INT_PIN    GPIO_PIN_5
#define INPUTS_IRQ_PRIO       1U

static volatile uint32_t sample_count = 0U;

void EXTI9_5_IRQHandler(void);

void inputs_Init(void)
{
	GPIO_InitTypeDef gpio = {0};

	__HAL_RCC_GPIOB_CLK_ENABLE();

	/* GPIO_MODE_IT_RISING deja el pin como entrada y programa la linea EXTI
	 * para el flanco de subida. El pull-down fija el nivel entre pulsos. */
	gpio.Pin  = INPUTS_MPU_INT_PIN;
	gpio.Mode = GPIO_MODE_IT_RISING;
	gpio.Pull = GPIO_PULLDOWN;
	HAL_GPIO_Init(INPUTS_MPU_INT_PORT, &gpio);

	HAL_NVIC_SetPriority(EXTI9_5_IRQn, INPUTS_IRQ_PRIO, 0U);
	HAL_NVIC_EnableIRQ(EXTI9_5_IRQn);
}

uint32_t inputs_GetSampleCount(void)
{
	return sample_count;   /* leer 32 bits es una sola instruccion */
}

/* ---- Rutina de interrupcion y callback de la HAL ---- */

void EXTI9_5_IRQHandler(void)
{
	HAL_GPIO_EXTI_IRQHandler(INPUTS_MPU_INT_PIN);   /* limpia la bandera y llama al callback */
}

void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
	if (GPIO_Pin == INPUTS_MPU_INT_PIN)
	{
		sample_count++;
	}
}
