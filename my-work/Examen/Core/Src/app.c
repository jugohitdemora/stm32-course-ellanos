/**
 ******************************************************************************
 * @file    app.c
 * @author  Emanuel Llanos Diaz <ellanos@unal.edu.co>
 * @brief   Aplicacion del parcial. Se construye por partes.
 *          Parcial Taller 5 - NUCLEO-F411RE
 ******************************************************************************
 *
 *  Parte 1: procesador a 100 MHz, LED de estado y salida MCO1.
 *
 *  Mientras llega el interprete de comandos, MCO1 se prueba con teclas
 *  sueltas en la consola:
 *
 *      h, l, p   fuente: HSI, LSE o PLL
 *      1 a 5     divisor
 ******************************************************************************
 */
#include <stdbool.h>
#include <stdint.h>
#include "stm32f4xx_hal.h"
#include "app.h"
#include "console.h"
#include "mco.h"

static void app_PrintMco(void);

void app_Init(void)
{
	console_Init();
	console_Print("\r\n==== Parcial Taller 5 ====\r\n");
	console_Print("SYSCLK = %lu Hz, PCLK1 = %lu Hz, PCLK2 = %lu Hz\r\n",
	              (unsigned long)HAL_RCC_GetSysClockFreq(),
	              (unsigned long)HAL_RCC_GetPCLK1Freq(),
	              (unsigned long)HAL_RCC_GetPCLK2Freq());
	mco_Init();
	app_PrintMco();
}

void app_Loop(void)
{
	char key = '\0';
	bool ok = true;

	if (!console_ReadChar(&key))
	{
		return;
	}
	switch (key)
	{
		case 'h':
			ok = mco_SetSource(MCO_SOURCE_HSI);
			break;
		case 'l':
			ok = mco_SetSource(MCO_SOURCE_LSE);
			break;
		case 'p':
			ok = mco_SetSource(MCO_SOURCE_PLL);
			break;
		case '1':
		case '2':
		case '3':
		case '4':
		case '5':
			ok = mco_SetPrescaler((uint8_t)(key - '0'));
			break;
		default:
			/* Las demas teclas no hacen nada */
			return;
	}
	if (!ok)
	{
		console_Print("No se pudo aplicar (el LSE no arranco)\r\n");
	}
	app_PrintMco();
}

static void app_PrintMco(void)
{
	static const char *const names[] = { "HSI", "LSE", "PLL" };

	console_Print("MCO1 en PA8: %s / %u -> %lu Hz\r\n",
	              names[mco_GetSource()], (unsigned)mco_GetPrescaler(),
	              (unsigned long)mco_GetFrequencyHz());
}
