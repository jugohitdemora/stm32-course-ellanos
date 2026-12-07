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
 *  Parte 6: pantalla OLED con el estado del sistema.
 *  Parte 7: pulsador, modos captura y juego.
 *
 *  El lazo principal hace dos cosas sin bloquearse:
 *    - Si llego una linea por la consola, la parte en comando y argumentos
 *      y la ejecuta. Escriba help para ver los comandos.
 *    - Segun el modo, redibuja la pantalla de estado cada 500 ms o
 *      avanza un paso del juego cada 120 ms.
 *
 *  Maquina de estados de los modos:
 *
 *      CAPTURA <--- pulsacion larga o comando mode ---> JUEGO
 *
 *  Un clic corto en el modo juego reinicia la carrera.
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
#include "game.h"
#include "i2c_bus.h"
#include "inputs.h"
#include "mco.h"
#include "screen.h"
#include "servo.h"

#define APP_PROMPT             "> "
#define APP_SCREEN_PERIOD_MS    500U

static app_mode_t current_mode = APP_MODE_CAPTURE;

static void app_StartRtc(void);
static void app_HandleButton(void);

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
	inputs_Init();
	if (!capture_Init())
	{
		console_Print("error: el acelerometro no responde\r\n");
	}
	if (!screen_Init())
	{
		console_Print("error: la pantalla no responde\r\n");
	}
	console_Print("Escriba help para ver los comandos\r\n" APP_PROMPT);
}

void app_Loop(void)
{
	static char line[CONSOLE_LINE_MAX + 1U];
	static uint32_t last_screen_ms = 0U;
	uint32_t period_ms;
	cmd_t cmd;

	if (console_ReadLine(line))
	{
		if (cmd_Parse(line, &cmd))
		{
			commands_Execute(&cmd);
		}
		console_Print(APP_PROMPT);
	}

	app_HandleButton();

	/* La resta sin signo da bien aunque HAL_GetTick() de la vuelta a cero */
	period_ms = (current_mode == APP_MODE_GAME) ? GAME_STEP_MS : APP_SCREEN_PERIOD_MS;
	if ((HAL_GetTick() - last_screen_ms) < period_ms)
	{
		return;
	}
	last_screen_ms = HAL_GetTick();
	if (current_mode == APP_MODE_GAME)
	{
		game_Step();
	}
	else
	{
		screen_ShowStatus();
	}
}

void app_SetMode(app_mode_t mode)
{
	if (mode == current_mode)
	{
		return;
	}
	current_mode = mode;
	if (mode == APP_MODE_GAME)
	{
		game_Start();
	}
	else
	{
		game_Stop();
	}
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

/* Pulsacion larga: cambia de modo. Clic: reinicia la carrera, solo en el
 * modo juego */
static void app_HandleButton(void)
{
	switch (inputs_GetButtonEvent())
	{
		case INPUTS_BUTTON_HOLD:
			app_SetMode((current_mode == APP_MODE_CAPTURE) ? APP_MODE_GAME : APP_MODE_CAPTURE);
			break;
		case INPUTS_BUTTON_CLICK:
			if (current_mode == APP_MODE_GAME)
			{
				game_Start();
			}
			break;
		case INPUTS_BUTTON_NONE:
		default:
			/* Nada que hacer */
			break;
	}
}
