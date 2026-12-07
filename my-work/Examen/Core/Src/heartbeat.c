/**
 ******************************************************************************
 * @file    heartbeat.c
 * @author  Emanuel Llanos Diaz <ellanos@unal.edu.co>
 * @brief   Latido del sistema: TIM2 conmuta el LED de estado desde su
 *          interrupcion.
 *          Parcial Taller 5 - NUCLEO-F411RE
 ******************************************************************************
 *
 *  El LED de estado es el LED2 del shield (verde), en PH1, igual que en la
 *  Tarea 1.
 *
 *  TIM2 (32 bits, APB1) cuenta a 10 kHz: 1 cuenta = 0.1 ms.
 *      PSC = f_timer / 10 kHz - 1 = 100 MHz / 10 kHz - 1 = 9999
 *      ARR = toggle_ms x 10 - 1   (250 ms -> 2499)
 *
 *  Regla del latido: el LED parpadea siempre desde la interrupcion de TIM2.
 *    - El LED se detiene              -> la CPU esta bloqueada.
 *    - El LED parpadea, sin respuesta -> la CPU esta bien, falla otra cosa.
 *
 *  Este archivo es el unico que define TIM2_IRQHandler y
 *  HAL_TIM_PeriodElapsedCallback: cada nombre debe existir una sola vez.
 ******************************************************************************
 */
#include "stm32f4xx_hal.h"
#include "heartbeat.h"
#include "system.h"

#define HB_TIM         TIM2
#define HB_TICK_HZ     10000U        /* el contador corre a 10 kHz */
#define HB_IRQ_PRIO    3U
#define HB_LED_PORT    GPIOH
#define HB_LED_PIN     GPIO_PIN_1    /* LED2 del shield */

/* static: solo este archivo lo toca */
static TIM_HandleTypeDef htim_hb;

void TIM2_IRQHandler(void);

void heartbeat_Init(uint32_t toggle_ms)
{
	GPIO_InitTypeDef gpio = {0};

	system_Assert(toggle_ms > 0U);

	/* 1. Relojes: GPIOH para el LED, TIM2 para el timer */
	__HAL_RCC_GPIOH_CLK_ENABLE();
	__HAL_RCC_TIM2_CLK_ENABLE();

	/* 2. Pin del LED: salida push-pull, sin resistencias internas */
	gpio.Pin   = HB_LED_PIN;
	gpio.Mode  = GPIO_MODE_OUTPUT_PP;
	gpio.Pull  = GPIO_NOPULL;
	gpio.Speed = GPIO_SPEED_FREQ_LOW;
	HAL_GPIO_Init(HB_LED_PORT, &gpio);

	/* 3. Registros del timer */
	htim_hb.Instance               = HB_TIM;
	htim_hb.Init.Prescaler         = (system_GetApb1TimerClock() / HB_TICK_HZ) - 1U;
	htim_hb.Init.CounterMode       = TIM_COUNTERMODE_UP;
	htim_hb.Init.Period            = (toggle_ms * (HB_TICK_HZ / 1000U)) - 1U;
	htim_hb.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
	htim_hb.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
	if (HAL_TIM_Base_Init(&htim_hb) != HAL_OK)
	{
		system_ErrorHandler();
	}

	/* 4. Interrupcion: primero el NVIC, despues arrancar el timer con su IT */
	HAL_NVIC_SetPriority(TIM2_IRQn, HB_IRQ_PRIO, 0U);
	HAL_NVIC_EnableIRQ(TIM2_IRQn);
	if (HAL_TIM_Base_Start_IT(&htim_hb) != HAL_OK)
	{
		system_ErrorHandler();
	}
}

/* ---- Rutina de interrupcion y callback de la HAL (reemplazan las __weak) ---- */
void TIM2_IRQHandler(void)
{
	HAL_TIM_IRQHandler(&htim_hb);
}

void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
	if (htim->Instance == HB_TIM)
	{
		HAL_GPIO_TogglePin(HB_LED_PORT, HB_LED_PIN);
	}
}
