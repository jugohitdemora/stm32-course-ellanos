/**
 ******************************************************************************
 * @file    commands.c
 * @author  Emanuel Llanos Diaz <ellanos@unal.edu.co>
 * @brief   Lo que hace cada comando de la consola.
 *          Parcial Taller 5 - NUCLEO-F411RE
 ******************************************************************************
 *
 *      help                    lista de comandos
 *      mco_src <hsi|lse|pll>   senal que sale por MCO1 (PA8)
 *      mco_div <1..5>          divisor de MCO1
 *      rtc_time                hora del DS1307
 *      rtc_date                fecha del DS1307
 *      rtc_settime <h> <m> <s> pone la hora (24 horas)
 *      rtc_setdate <d> <m> <a> pone la fecha (ano de 0 a 99)
 *
 *  Un switch llama al manejador de cada comando. No se usan punteros a
 *  funcion (regla 9 de "The Power of 10").
 ******************************************************************************
 */
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "commands.h"
#include "console.h"
#include "ds1307.h"
#include "mco.h"

static void commands_Help(void);
static void commands_McoSource(const cmd_t *cmd);
static void commands_McoDivider(const cmd_t *cmd);
static void commands_PrintMco(void);
static void commands_RtcShow(bool show_date);
static void commands_RtcSet(const cmd_t *cmd, bool set_date);
static bool commands_ParseThree(const cmd_t *cmd, uint8_t *values);

void commands_Execute(const cmd_t *cmd)
{
	if ((cmd->id != CMD_UNKNOWN) && cmd->too_many_args)
	{
		console_Print("error: sobran argumentos\r\n");
		return;
	}

	switch (cmd->id)
	{
		case CMD_HELP:
			commands_Help();
			break;
		case CMD_MCO_SRC:
			commands_McoSource(cmd);
			break;
		case CMD_MCO_DIV:
			commands_McoDivider(cmd);
			break;
		case CMD_RTC_TIME:
			commands_RtcShow(false);
			break;
		case CMD_RTC_DATE:
			commands_RtcShow(true);
			break;
		case CMD_RTC_SETTIME:
			commands_RtcSet(cmd, false);
			break;
		case CMD_RTC_SETDATE:
			commands_RtcSet(cmd, true);
			break;
		case CMD_UNKNOWN:
		default:
			console_Print("error: comando desconocido '%s' (escriba help)\r\n", cmd->name);
			break;
	}
}

static void commands_Help(void)
{
	console_Print("Comandos:\r\n");
	console_Print("  help                     esta lista\r\n");
	console_Print("  mco_src <hsi|lse|pll>    senal de MCO1 en PA8\r\n");
	console_Print("  mco_div <1..5>           divisor de MCO1\r\n");
	console_Print("  rtc_time                 muestra la hora\r\n");
	console_Print("  rtc_date                 muestra la fecha\r\n");
	console_Print("  rtc_settime <h> <m> <s>  pone la hora, formato de 24 h\r\n");
	console_Print("  rtc_setdate <d> <m> <a>  pone la fecha, ano de 0 a 99\r\n");
}

static void commands_RtcShow(bool show_date)
{
	ds1307_time_t now;

	if (!ds1307_GetTime(&now))
	{
		console_Print("error: el RTC no responde\r\n");
		return;
	}
	if (show_date)
	{
		console_Print("fecha: %02u/%02u/20%02u\r\n", (unsigned)now.day,
		              (unsigned)now.month, (unsigned)now.year);
	}
	else
	{
		console_Print("hora: %02u:%02u:%02u\r\n", (unsigned)now.hours,
		              (unsigned)now.minutes, (unsigned)now.seconds);
	}
}

/* Lee la fecha y la hora actuales, cambia una de las dos y escribe todo de
 * nuevo. El DS1307 no revisa los valores: se revisan aqui. */
static void commands_RtcSet(const cmd_t *cmd, bool set_date)
{
	ds1307_time_t now;
	uint8_t values[3] = {0U, 0U, 0U};
	bool valid;

	if (!commands_ParseThree(cmd, values))
	{
		console_Print(set_date ? "uso: rtc_setdate <dia> <mes> <ano>\r\n"
		                       : "uso: rtc_settime <hora> <min> <seg>\r\n");
		return;
	}
	if (!ds1307_GetTime(&now))
	{
		console_Print("error: el RTC no responde\r\n");
		return;
	}
	if (set_date)
	{
		valid = (values[0] >= 1U) && (values[0] <= 31U) &&
		        (values[1] >= 1U) && (values[1] <= 12U) && (values[2] <= 99U);
		now.day   = values[0];
		now.month = values[1];
		now.year  = values[2];
	}
	else
	{
		valid = (values[0] <= 23U) && (values[1] <= 59U) && (values[2] <= 59U);
		now.hours   = values[0];
		now.minutes = values[1];
		now.seconds = values[2];
	}
	if (!valid)
	{
		console_Print("error: valor fuera de rango\r\n");
		return;
	}
	if (!ds1307_SetTime(&now))
	{
		console_Print("error: el RTC no responde\r\n");
		return;
	}
	commands_RtcShow(set_date);
}

/* Convierte los tres argumentos del comando a numeros de 0 a 255 */
static bool commands_ParseThree(const cmd_t *cmd, uint8_t *values)
{
	uint32_t number = 0U;
	uint8_t i;

	if (cmd->argc != 3U)
	{
		return false;
	}
	for (i = 0U; i < 3U; i++)
	{
		if ((!cmd_ParseNumber(cmd->argv[i], &number)) || (number > 255U))
		{
			return false;
		}
		values[i] = (uint8_t)number;
	}
	return true;
}

static void commands_McoSource(const cmd_t *cmd)
{
	mco_source_t source;

	if (cmd->argc != 1U)
	{
		console_Print("uso: mco_src <hsi|lse|pll>\r\n");
		return;
	}
	if (strcmp(cmd->argv[0], "hsi") == 0)
	{
		source = MCO_SOURCE_HSI;
	}
	else if (strcmp(cmd->argv[0], "lse") == 0)
	{
		source = MCO_SOURCE_LSE;
	}
	else if (strcmp(cmd->argv[0], "pll") == 0)
	{
		source = MCO_SOURCE_PLL;
	}
	else
	{
		console_Print("error: la fuente debe ser hsi, lse o pll\r\n");
		return;
	}
	if (!mco_SetSource(source))
	{
		console_Print("error: el LSE no arranco\r\n");
		return;
	}
	commands_PrintMco();
}

static void commands_McoDivider(const cmd_t *cmd)
{
	uint32_t divider = 0U;

	if ((cmd->argc != 1U) || (!cmd_ParseNumber(cmd->argv[0], &divider)))
	{
		console_Print("uso: mco_div <1..5>\r\n");
		return;
	}
	if ((divider > MCO_PRESCALER_MAX) || (!mco_SetPrescaler((uint8_t)divider)))
	{
		console_Print("error: el divisor va de 1 a 5\r\n");
		return;
	}
	commands_PrintMco();
}

static void commands_PrintMco(void)
{
	static const char *const names[] = { "HSI", "LSE", "PLL" };

	console_Print("MCO1 en PA8: %s / %u -> %lu Hz\r\n",
	              names[mco_GetSource()], (unsigned)mco_GetPrescaler(),
	              (unsigned long)mco_GetFrequencyHz());
}
