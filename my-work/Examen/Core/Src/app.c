/**
 ******************************************************************************
 * @file    app.c
 * @author  Emanuel Llanos Diaz <ellanos@unal.edu.co>
 * @brief   Aplicacion del parcial. Se construye por partes.
 *          Parcial Taller 5 - NUCLEO-F411RE
 ******************************************************************************
 *
 *  Parte 1: procesador a 100 MHz, LED de estado y salida MCO1.
 *  Parte 2: comandos por la consola, con recepcion por DMA.
 *
 *  El lazo principal espera una linea, la parte en comando y argumentos, y
 *  la ejecuta. Escriba help en la consola para ver los comandos.
 ******************************************************************************
 */
#include "stm32f4xx_hal.h"
#include "app.h"
#include "cmd_parser.h"
#include "commands.h"
#include "console.h"
#include "mco.h"

#define APP_PROMPT   "> "

void app_Init(void)
{
	console_Init();
	console_Print("\r\n==== Parcial Taller 5 ====\r\n");
	console_Print("SYSCLK = %lu Hz, PCLK1 = %lu Hz, PCLK2 = %lu Hz\r\n",
	              (unsigned long)HAL_RCC_GetSysClockFreq(),
	              (unsigned long)HAL_RCC_GetPCLK1Freq(),
	              (unsigned long)HAL_RCC_GetPCLK2Freq());
	mco_Init();
	console_Print("Escriba help para ver los comandos\r\n" APP_PROMPT);
}

void app_Loop(void)
{
	static char line[CONSOLE_LINE_MAX + 1U];
	cmd_t cmd;

	if (!console_ReadLine(line))
	{
		return;
	}
	if (cmd_Parse(line, &cmd))
	{
		commands_Execute(&cmd);
	}
	console_Print(APP_PROMPT);
}
