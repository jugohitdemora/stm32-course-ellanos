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
 *  Parte 3: reloj de tiempo real DS1307 en el bus I2C 1.
 *  Parte 4: acelerometro MPU-6050, captura por rafaga.
 *  Parte 5: servo en PC6 con PWM de TIM3.
 *
 *  El lazo principal espera una linea, la parte en comando y argumentos, y
 *  la ejecuta. Escriba help en la consola para ver los comandos.
 ******************************************************************************
 */
#include <stdbool.h>
#include "stm32f4xx_hal.h"
#include "app.h"
#include "capture.h"
#include "cmd_parser.h"
#include "commands.h"
#include "console.h"
#include "ds1307.h"
#include "i2c_bus.h"
#include "mco.h"
#include "servo.h"

#define APP_PROMPT   "> "

static void app_StartRtc(void);

void app_Init(void)
{
	console_Init();
	console_Print("\r\n==== Parcial Taller 5 ====\r\n");
	console_Print("SYSCLK = %lu Hz, PCLK1 = %lu Hz, PCLK2 = %lu Hz\r\n",
	              (unsigned long)HAL_RCC_GetSysClockFreq(),
	              (unsigned long)HAL_RCC_GetPCLK1Freq(),
	              (unsigned long)HAL_RCC_GetPCLK2Freq());
	mco_Init();
	app_StartRtc();
	if (!servo_Init())
	{
		console_Print("error: el PWM del servo no inicio\r\n");
	}
	if (!capture_Init())
	{
		console_Print("error: el acelerometro no responde\r\n");
	}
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

/* El bus 1 ya tiene resistencias de pull-up en el modulo OLED, por eso las
 * internas quedan apagadas. Un DS1307 sin pila arranca con el oscilador
 * detenido y hay que encenderlo. */
static void app_StartRtc(void)
{
	bool was_halted = false;

	if (!i2c_bus_Init(I2C_BUS_1, false))
	{
		console_Print("error: el bus I2C 1 no inicio\r\n");
		return;
	}
	if (!ds1307_Start(&was_halted))
	{
		console_Print("error: el RTC no responde\r\n");
		return;
	}
	if (was_halted)
	{
		console_Print("RTC: estaba detenido, ponga la hora con rtc_settime\r\n");
	}
}
