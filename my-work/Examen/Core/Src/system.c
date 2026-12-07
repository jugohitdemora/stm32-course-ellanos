/**
 ******************************************************************************
 * @file    system.c
 * @author  Emanuel Llanos Diaz <ellanos@unal.edu.co>
 * @brief   Reloj del sistema, reloj de los timers y manejo de errores.
 *          Parcial Taller 5 - NUCLEO-F411RE
 ******************************************************************************
 *
 *  El procesador trabaja a 100 MHz. La fuente es el oscilador interno HSI de
 *  16 MHz, multiplicado por el PLL:
 *
 *      HSI 16 MHz --/M=8--> 2 MHz --xN=100--> 200 MHz --/P=2--> 100 MHz
 *
 *      SYSCLK = HCLK = 100 MHz
 *      PCLK1  =  50 MHz   (APB1 dividido entre 2, su limite es 50 MHz)
 *      PCLK2  = 100 MHz   (APB2 sin dividir)
 *
 *  El cristal externo HSE no se usa: sus pines son PH0 y PH1, y el shield
 *  los ocupa.
 *
 *  A 100 MHz la memoria flash necesita 3 ciclos de espera por lectura, y el
 *  regulador interno debe estar en la escala 1 de voltaje. Los dos ajustes
 *  se hacen antes de subir la frecuencia.
 ******************************************************************************
 */
#include "stm32f4xx_hal.h"
#include "system.h"

#define SYSTEM_PLL_M   8U      /* 16 MHz / 8 = 2 MHz a la entrada del VCO */
#define SYSTEM_PLL_N   100U    /* 2 MHz x 100 = 200 MHz en el VCO         */
#define SYSTEM_PLL_Q   5U      /* 200 MHz / 5 = 40 MHz (USB, sin uso)     */

void system_ClockConfig(void)
{
	RCC_OscInitTypeDef osc = {0};
	RCC_ClkInitTypeDef clk = {0};

	/* 1. Regulador interno en escala 1: requisito para pasar de 84 MHz */
	__HAL_RCC_PWR_CLK_ENABLE();
	__HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

	/* 2. HSI encendido y PLL configurado para entregar 100 MHz */
	osc.OscillatorType      = RCC_OSCILLATORTYPE_HSI;
	osc.HSIState            = RCC_HSI_ON;
	osc.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
	osc.PLL.PLLState        = RCC_PLL_ON;
	osc.PLL.PLLSource       = RCC_PLLSOURCE_HSI;
	osc.PLL.PLLM            = SYSTEM_PLL_M;
	osc.PLL.PLLN            = SYSTEM_PLL_N;
	osc.PLL.PLLP            = RCC_PLLP_DIV2;
	osc.PLL.PLLQ            = SYSTEM_PLL_Q;
	if (HAL_RCC_OscConfig(&osc) != HAL_OK)
	{
		system_ErrorHandler();
	}

	/* 3. El PLL pasa a ser el reloj del sistema. APB1 se divide entre 2 */
	clk.ClockType      = RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_HCLK |
	                     RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
	clk.SYSCLKSource   = RCC_SYSCLKSOURCE_PLLCLK;
	clk.AHBCLKDivider  = RCC_SYSCLK_DIV1;
	clk.APB1CLKDivider = RCC_HCLK_DIV2;
	clk.APB2CLKDivider = RCC_HCLK_DIV1;
	if (HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_3) != HAL_OK)
	{
		system_ErrorHandler();
	}
}

/* Un timer de APB1 recibe PCLK1 cuando el divisor de APB1 es 1, y el doble
 * de PCLK1 en cualquier otro caso. Con PCLK1 = 50 MHz recibe 100 MHz. */
uint32_t system_GetApb1TimerClock(void)
{
	uint32_t pclk1;

	pclk1 = HAL_RCC_GetPCLK1Freq();
	if ((RCC->CFGR & RCC_CFGR_PPRE1) == RCC_CFGR_PPRE1_DIV1)
	{
		return pclk1;
	}
	return 2U * pclk1;
}

void system_Assert(bool condition)
{
	if (!condition)
	{
		system_ErrorHandler();
	}
}

void system_ErrorHandler(void)
{
	/* Con las interrupciones apagadas el LED de estado deja de parpadear */
	__disable_irq();
	while (1)
	{
		/* El depurador muestra en la pila de llamadas quien llego aqui */
	}
}
